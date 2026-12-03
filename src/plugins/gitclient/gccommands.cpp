// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gccommands.cpp - the commands of the Git window (gccmds.h): the menu bar, the toolbar, the
// context menus, the bands and the window's keys all end in CGcFrame::OnCommand. Write and
// network operations run through GcRunJob (gcops.h): journaled, with safety snapshots of what
// they throw away, never two at a time in one repository.

#include "precomp.h"
#include "gcframe.h"
#include "gccmds.h"
#include "gcops.h"
#include "gcdialogs.h"
#include "gcdiffwnd.h"
#include "gcform.h"
#include "gcicons.h"

static std::vector<std::string> GcPathsOf(const std::vector<CGcFileItem>& files, bool withOrig = false)
{
    std::vector<std::string> p;
    for (const CGcFileItem& f : files)
    {
        p.push_back(f.Path);
        if (withOrig && !f.OrigPath.empty())
            p.push_back(f.OrigPath);
    }
    return p;
}

// up to 10 names for a question, "..." after them
static std::wstring GcNameList(const std::vector<CGcFileItem>& files)
{
    std::wstring s;
    for (size_t i = 0; i < files.size() && i < 10; i++)
        s += L"    " + GcW(files[i].Path) + L"\n";
    if (files.size() > 10)
        s += L"    ...\n";
    return s;
}

static std::string GcShortRef(const std::string& full)
{
    if (full.compare(0, 11, "refs/heads/") == 0)
        return full.substr(11);
    if (full.compare(0, 10, "refs/tags/") == 0)
        return full.substr(10);
    if (full.compare(0, 13, "refs/remotes/") == 0)
        return full.substr(13);
    return full;
}

// the remote a command without a choice uses: the upstream's remote, "origin", the first one
static std::string GcDefaultRemote(CGcTabRepo* repo)
{
    if (repo->Upstream.compare(0, 13, "refs/remotes/") == 0)
    {
        std::string rest = repo->Upstream.substr(13);
        for (const std::string& r : repo->Remotes)
            if (rest.compare(0, r.size() + 1, r + "/") == 0)
                return r;
    }
    for (const std::string& r : repo->Remotes)
        if (r == "origin")
            return r;
    return repo->Remotes.empty() ? std::string() : repo->Remotes.front();
}

static std::wstring GcTempFolder()
{
    WCHAR tmp[MAX_PATH + 1];
    DWORD n = GetTempPathW(_countof(tmp), tmp);
    if (n == 0 || n > MAX_PATH)
        return std::wstring();
    std::wstring dir = std::wstring(tmp) + L"TandemGitClient";
    CreateDirectoryW(dir.c_str(), NULL);
    return dir;
}

// writes the content of 'path' at 'rev' ("HEAD", an oid, ":2" ...) to a temporary file (worker)
static std::wstring GcExtractTemp(const CGcRepoCtx& ctx, const std::string& rev, const std::string& path, const std::wstring& tag)
{
    std::string data;
    if (!GcCatFile(ctx, rev, path, &data))
        return std::wstring();
    std::wstring dir = GcTempFolder();
    if (dir.empty())
        return std::wstring();
    dir += L"\\" + tag;
    CreateDirectoryW(dir.c_str(), NULL);
    std::string name = path;
    size_t sl = name.rfind('/');
    if (sl != std::string::npos)
        name = name.substr(sl + 1);
    std::wstring file = dir + L"\\" + GcW(name);
    HANDLE h = CreateFileW(file.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return std::wstring();
    DWORD w = 0;
    BOOL ok = WriteFile(h, data.data(), (DWORD)data.size(), &w, NULL) && w == data.size();
    CloseHandle(h);
    if (!ok)
        return std::wstring();
    SetFileAttributesW(file.c_str(), FILE_ATTRIBUTE_READONLY);
    return file;
}

// moves files to the Recycle Bin; 'error' = why not
static bool GcRecycle(const std::vector<std::wstring>& files, std::wstring* error)
{
    if (files.empty())
        return true;
    std::wstring list;
    for (const std::wstring& f : files)
    {
        list += f;
        list.push_back(L'\0');
    }
    list.push_back(L'\0');
    SHFILEOPSTRUCTW op = {};
    op.wFunc = FO_DELETE;
    op.pFrom = list.c_str();
    op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI;
    int r = SHFileOperationW(&op);
    if (r != 0 || op.fAnyOperationsAborted)
    {
        if (error != nullptr)
            *error = GcFormat(L"0x%X", r);
        return false;
    }
    return true;
}

static bool GcDeleteTree(const std::wstring& path)
{
    DWORD a = GetFileAttributesW(path.c_str());
    if (a == INVALID_FILE_ATTRIBUTES)
        return true;
    if ((a & FILE_ATTRIBUTE_DIRECTORY) != 0 && (a & FILE_ATTRIBUTE_REPARSE_POINT) == 0)
    {
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW((path + L"\\*").c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE)
        {
            do
            {
                if (wcscmp(fd.cFileName, L".") != 0 && wcscmp(fd.cFileName, L"..") != 0)
                    GcDeleteTree(path + L"\\" + fd.cFileName);
            } while (FindNextFileW(h, &fd));
            FindClose(h);
        }
        return RemoveDirectoryW(path.c_str()) != 0;
    }
    if (a & FILE_ATTRIBUTE_READONLY)
        SetFileAttributesW(path.c_str(), a & ~FILE_ATTRIBUTE_READONLY);
    if (a & FILE_ATTRIBUTE_DIRECTORY)
        return RemoveDirectoryW(path.c_str()) != 0;
    return DeleteFileW(path.c_str()) != 0;
}

// appends a line to a text file (.gitignore, info/exclude), keeping its bytes
static bool GcAppendLine(const std::wstring& file, const std::string& line)
{
    std::string data;
    HANDLE h = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h != INVALID_HANDLE_VALUE)
    {
        LARGE_INTEGER sz;
        if (!GetFileSizeEx(h, &sz) || sz.QuadPart >= 16 * 1024 * 1024)
        {
            CloseHandle(h); // never rewritten from a partial read
            return false;
        }
        {
            data.resize((size_t)sz.QuadPart);
            DWORD r = 0;
            if (!data.empty() && !ReadFile(h, &data[0], (DWORD)data.size(), &r, NULL))
            {
                CloseHandle(h);
                return false;
            }
            data.resize(r);
        }
        CloseHandle(h);
    }
    else if (GetLastError() != ERROR_FILE_NOT_FOUND)
        return false; // exists but cannot be read (locked, denied): never replaced by the new line alone
    bool crlf = data.find("\r\n") != std::string::npos;
    if (!data.empty() && data.back() != '\n')
        data += crlf ? "\r\n" : "\n";
    for (char c : line) // a multi-line pattern (several files) gets the file's line ends
    {
        if (c == '\n' && crlf)
            data += '\r';
        data += c;
    }
    data += crlf ? "\r\n" : "\n";
    std::wstring tmp = file + L".tc-tmp";
    h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    DWORD w = 0;
    BOOL ok = WriteFile(h, data.data(), (DWORD)data.size(), &w, NULL) && w == data.size();
    ok = FlushFileBuffers(h) && ok;
    CloseHandle(h);
    if (!ok || !MoveFileExW(tmp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    {
        DeleteFileW(tmp.c_str());
        return false;
    }
    return true;
}

static std::wstring GcEditText(HWND edit)
{
    int len = edit != NULL ? GetWindowTextLengthW(edit) : 0;
    std::wstring s(len, L'\0');
    if (len > 0)
        GetWindowTextW(edit, &s[0], len + 1);
    return s;
}

// a commit message for Git: LF line ends, UTF-8
static std::string GcMessageU8(const std::wstring& text)
{
    std::wstring t;
    for (wchar_t c : text)
        if (c != L'\r')
            t += c;
    while (!t.empty() && (t.back() == L'\n' || t.back() == L' '))
        t.pop_back();
    return GcU8(t) + "\n";
}

// ---------------------------------------------------------------------------
// files of the Actions commands

std::vector<CGcFileItem> CGcFrame::CurrentFiles(int* kind)
{
    CGcTabRepo* repo = Repo();
    *kind = 0;
    if (repo == nullptr)
        return {};
    if (repo->View == 0)
    {
        CGcFilesView* v = FilesFocus == &StagedList ? &StagedList : &UnstagedList;
        std::vector<CGcFileItem> sel = v->Selected();
        if (sel.empty() && FilesFocus == nullptr && !StagedList.Selected().empty())
        {
            v = &StagedList;
            sel = v->Selected();
        }
        *kind = v->Kind;
        return sel;
    }
    *kind = 0;
    return Changed.Selected();
}

void CGcFrame::ShowDiff(const CGcFileItem& file, int kind, const std::string& a, const std::string& b)
{
    GcShowDiffWindow(this, file, kind, a, b);
}

void CGcFrame::OpenTerminal()
{
    CGcTabRepo* repo = Repo();
    if (repo == nullptr || repo->IsBare())
        return;
    if (!SalamanderGeneral->OpenCommandShellW(repo->Paths.TopLevel.c_str()))
        MessageBeep(MB_ICONEXCLAMATION);
}

void CGcFrame::RunJournalUndo()
{
    GcUndoLast(this);
}

// ---------------------------------------------------------------------------
// commit

void CGcFrame::CommitNow(bool stageAll)
{
    CGcTabRepo* repo = Repo();
    if (repo == nullptr || repo->IsBare())
        return;
    std::wstring text = GcEditText(CommitEdit);
    bool blank = text.find_first_not_of(L" \t\r\n") == std::wstring::npos;
    bool inOp = repo->State.Merge || repo->State.CherryPick || repo->State.Revert;
    if (blank && !CommitAmend && !inOp)
    {
        ShowInfo(GcStr(IDS_E_EMPTYMSG));
        SetView(0);
        SetFocus(CommitEdit);
        return;
    }
    int staged = 0, changes = 0, conflicts = 0;
    for (const CSalGitStatusEntry& e : repo->Status.Entries)
    {
        if (e.Kind == sgskIgnored)
            continue;
        changes++;
        if (e.Kind == sgskUnmerged)
            conflicts++;
        else if (e.Kind != sgskUntracked && e.IndexState != '.')
            staged++;
    }
    if (conflicts > 0)
    {
        ShowInfo(GcFormatStr(IDS_E_CONFLICTSREMAIN, conflicts));
        return;
    }
    if (!stageAll && staged == 0 && !CommitAmend && !inOp)
    {
        ShowInfo(GcStr(IDS_E_NOTHINGSTAGED));
        return;
    }
    if (repo->UsesLfs && !GcDetectGitCached().Lfs.Valid)
    {
        ShowInfo(GcStr(IDS_E_LFSREADONLY));
        return;
    }
    if (repo->UserName.empty() || repo->UserEmail.empty())
    {
        if (!GcIdentityDialog(this))
            return;
        // the identity is read again by the refresh; the commit uses Git's own lookup
    }
    if (CommitAmend && !repo->Upstream.empty() && repo->Ahead == 0 && !repo->HeadOid.empty())
    {
        std::wstring up = GcW(GcShortRef(repo->Upstream));
        if (Box(GcFormatStr(IDS_Q_AMENDPUSHED, up.c_str()), MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES)
            return;
    }
    CGcJob job;
    job.OpId = IDS_OP_COMMIT;
    job.Op = CommitAmend ? "amend" : "commit";
    job.RefreshHistory = true;
    if (stageAll)
    {
        CGcJobStep add;
        add.Args = {L"add", L"-A"};
        job.Steps.push_back(add);
    }
    CGcJobStep c;
    c.Args = {L"commit"};
    if (blank)
        c.Args.push_back(L"--no-edit");
    else
    {
        c.Args.push_back(L"-F");
        c.Args.push_back(L"-");
        c.HasStdin = true;
        c.Stdin = GcMessageU8(text);
        job.Summary = GcU8(text.substr(0, text.find_first_of(L"\r\n")));
    }
    if (CommitAmend)
        c.Args.push_back(L"--amend");
    if (CommitSignOff)
        c.Args.push_back(L"--signoff");
    if (CommitNoVerify)
        c.Args.push_back(L"--no-verify");
    job.Steps.push_back(c);
    bool push = CommitPush && !repo->Upstream.empty();
    int id = repo->Id;
    job.After = [this, id, push](const CGcResult& r)
    {
        CGcTabRepo* repo = TabById(id);
        if (repo == nullptr || !r.Ok())
            return false;
        if (repo == Repo())
        {
            SetWindowTextW(CommitEdit, L"");
            CommitAmend = false;
            UpdateCommitBar();
        }
        repo->DraftMessage.clear();
        repo->Amend = false;
        GcSaveDraft(repo);
        if (push && repo == Repo())
        {
            CGcJob pj;
            pj.OpId = IDS_OP_PUSH;
            pj.Class = gccNetwork;
            CGcJobStep s;
            s.Args = {L"push", L"--progress"};
            pj.Steps.push_back(s);
            // after this job ends: the commit job refreshes, then the push starts
            auto* fn = new std::function<void()>([this, pj]()
                                                 { GcRunJob(this, pj); });
            if (!PostMessageW(HWindow, WM_GC_ASYNC, 0, (LPARAM)fn))
                delete fn;
        }
        return false;
    };
    GcRunJob(this, job);
}

// ---------------------------------------------------------------------------
// helpers of the commands

// asks before a write: a form with a warning / question icon and the action's own button
static bool GcAsk(CGcFrame* f, const std::wstring& text, int buttonText, int icon = 3)
{
    CGcForm form;
    form.Title = GcStr(IDS_PLUGINNAME);
    form.IconKind = icon;
    form.WidthDip = 460;
    form.AddText(text);
    form.AddButton(IDOK, GcStr(buttonText));
    form.AddButton(IDCANCEL, GcStr(IDS_BTN_CANCEL));
    CGcModalScope modal;
    return form.Show(f->HWindow) == IDOK;
}

static bool GcProtectedRefused(CGcFrame* f, CGcTabRepo* repo, const std::string& branch)
{
    if (!branch.empty() && SalGitBranchProtected(repo->Settings.Protected, branch))
    {
        f->ShowInfo(GcFormatStr(IDS_E_PROTECTED, GcW(branch).c_str()));
        return true;
    }
    return false;
}

// the commit of the command: the context menu's, else the focused History row
static std::string GcCommandOid(CGcFrame* f, CGcTabRepo* repo)
{
    if (!f->CtxOid.empty())
        return f->CtxOid;
    int row = f->History.List.FocusRow();
    int c = row >= 0 ? f->History.CommitRow(row) : -1;
    if (c >= 0 && c < (int)repo->Commits.size())
        return repo->Commits[c].Oid;
    return std::string();
}

static const CSalGitLogRecord* GcCommitOf(CGcTabRepo* repo, const std::string& oid)
{
    int row = repo->Graph->RowOf(oid);
    if (row >= 0 && row < (int)repo->Commits.size())
        return &repo->Commits[row];
    return nullptr;
}

// the target of Merge / Rebase / Checkout from a context menu: a ref name or an oid
static std::string GcContextTarget(CGcFrame* f)
{
    if (!f->CtxRef.empty())
        return f->CtxRef;
    return f->CtxOid;
}

static std::wstring GcTargetText(const std::string& t)
{
    if (SalGitIsHexOid(t))
        return GcW(t.substr(0, 7));
    return GcW(GcShortRef(t));
}

// a checkout that fails because of local changes offers Stash and Continue
static void GcCheckoutJob(CGcFrame* f, std::vector<std::wstring> args, bool retried = false);

static void GcCheckoutJob(CGcFrame* f, std::vector<std::wstring> args, bool retried)
{
    CGcTabRepo* repo = f->Repo();
    if (repo == nullptr)
        return;
    CGcJob job;
    job.OpId = IDS_OP_CHECKOUT;
    job.Op = "checkout";
    job.RefreshHistory = true;
    CGcJobStep s;
    s.Args = args;
    job.Steps.push_back(s);
    int id = repo->Id;
    job.After = [f, id, args, retried](const CGcResult& r)
    {
        if (r.Ok() || retried)
            return false;
        if (r.Err.find("would be overwritten") == std::string::npos)
            return false;
        CGcTabRepo* repo = f->TabById(id);
        if (repo == nullptr || repo != f->Repo())
            return false;
        if (!GcAsk(f, GcFormatStr(IDS_Q_STASHFIRST, GcStr(IDS_OP_CHECKOUT).c_str()), IDS_BTN_STASHRUN))
            return true;
        CGcJob j2;
        j2.OpId = IDS_OP_CHECKOUT;
        j2.Op = "checkout";
        j2.RefreshHistory = true;
        CGcJobStep st;
        st.Args = {L"stash", L"push", L"--include-untracked", L"-m", L"Tandem Commander: before checkout"};
        j2.Steps.push_back(st);
        CGcJobStep co;
        co.Args = args;
        j2.Steps.push_back(co);
        CGcJobStep pop;
        pop.Args = {L"stash", L"pop"};
        j2.Steps.push_back(pop);
        auto* fn = new std::function<void()>([f, j2]()
                                             { GcRunJob(f, j2); });
        if (!PostMessageW(f->HWindow, WM_GC_ASYNC, 0, (LPARAM)fn))
            delete fn;
        return true;
    };
    GcRunJob(f, job);
}

static void GcSimpleJob(CGcFrame* f, int opId, std::vector<std::wstring> args, CGcClass cls = gccWrite, const std::string& op = std::string(),
                        bool history = false)
{
    CGcJob job;
    job.OpId = opId;
    job.Op = op;
    job.Class = cls;
    job.RefreshHistory = history;
    CGcJobStep s;
    s.Args = args;
    job.Steps.push_back(s);
    GcRunJob(f, job);
}

// a merge / rebase / cherry-pick that stops on conflicts is not an error: the banner leads on
static std::function<bool(const CGcResult&)> GcConflictsAreState(CGcFrame* f)
{
    return [f](const CGcResult& r)
    {
        if (r.Ok())
            return false;
        std::string all = r.Out + r.Err;
        if (all.find("CONFLICT") != std::string::npos || all.find("could not apply") != std::string::npos ||
            all.find("Resolve all conflicts") != std::string::npos)
        {
            f->SetView(0);
            return true;
        }
        return false;
    };
}

static POINT GcDropPoint(CGcFrame* f, HWND from, int id)
{
    POINT pt;
    GetCursorPos(&pt);
    CGcBand* bands[] = {&f->History.FilterBar, &f->StatusFilterBar, &f->CommitBar, &f->StatusBar, &f->Banner, &f->ProgressBar};
    for (CGcBand* b : bands)
        if (from != NULL && b->HWindow == from)
        {
            RECT r = b->ItemRect(id);
            if (r.right > r.left)
            {
                pt.x = r.left;
                pt.y = r.bottom;
                ClientToScreen(from, &pt);
            }
        }
    return pt;
}

static void GcSaveRepoSettings(CGcTabRepo* repo)
{
    GcRepoTouch(repo->Settings);
}

// ---------------------------------------------------------------------------
// the command dispatcher

void CGcFrame::OnCommand(int id, HWND from, int code)
{
    (void)code;
    CGcTabRepo* repo = Repo();
    // a command of a context menu clears its context afterwards
    struct CCtxReset
    {
        CGcFrame* F;
        ~CCtxReset()
        {
            F->CtxRef.clear();
            F->CtxOid.clear();
        }
    } ctxReset{this};

    if (id >= CM_RECENT0 && id < CM_RECENT0 + GC_RECENT_MAX)
    {
        CGcConfig cfg = GcConfigGet();
        int i = id - CM_RECENT0;
        if (i < (int)cfg.Recent.size())
            OpenPath(cfg.Recent[i].Path, true);
        return;
    }
    if (repo == nullptr && !CmdEnabled(id))
        return;
    if (repo != nullptr && id >= CM_COMMIT && id < CM_DETECTGIT && !CmdEnabled(id) && id != CM_STAGE && id != CM_UNSTAGE &&
        id != CM_DISCARD)
    {
        // a key of a disabled command (the menu shows it disabled)
        MessageBeep(MB_OK);
        return;
    }

    switch (id)
    {
    // --- File ---
    case CM_NEWTAB:
    case CM_OPENREPO:
    case CM_B_WELCOME_OPEN:
    {
        std::wstring start = repo != nullptr ? SalGitParentFolder(repo->Paths.TopLevel) : std::wstring();
        std::wstring folder;
        {
            CGcModalScope modal;
            folder = GcPickFolder(HWindow, GcStr(IDS_L_SELECTFOLDER), start);
        }
        if (!folder.empty())
            OpenPath(folder, true);
        return;
    }
    case CM_CLONE:
    case CM_B_WELCOME_CLONE:
        GcCloneDialog(this);
        return;
    case CM_INIT:
    case CM_B_WELCOME_INIT:
        GcInitDialog(this, std::wstring());
        return;
    case CM_CLOSETAB:
        CloseTab(Active);
        return;
    case CM_CLOSEWND:
        PostMessageW(HWindow, WM_CLOSE, 0, 0);
        return;

    // --- Edit ---
    case CM_UNDO:
        GcUndoLast(this);
        return;
    case CM_COPY:
    {
        HWND fh = GetFocus();
        WCHAR cls[32] = L"";
        if (fh != NULL)
            GetClassNameW(fh, cls, _countof(cls));
        if (_wcsicmp(cls, L"Edit") == 0)
        {
            SendMessageW(fh, WM_COPY, 0, 0);
            return;
        }
        if (repo == nullptr)
            return;
        if (fh == History.List.HWindow)
        {
            OnCommand(CM_COPYSHA, NULL, 0);
            return;
        }
        if (fh == Sidebar.List.HWindow)
        {
            int r = Sidebar.List.FocusRow();
            if (r >= 0 && r < (int)Sidebar.Rows.size())
                GcCopyText(HWindow, Sidebar.Rows[r].Ref == "HEAD" ? Sidebar.Rows[r].Text : GcW(GcShortRef(Sidebar.Rows[r].Ref)));
            return;
        }
        int k;
        std::vector<CGcFileItem> files = CurrentFiles(&k);
        std::wstring t;
        for (const CGcFileItem& f : files)
            t += GcW(f.Path) + L"\r\n";
        if (!t.empty())
            GcCopyText(HWindow, t);
        return;
    }
    case CM_SELECTALL:
    {
        HWND fh = GetFocus();
        WCHAR cls[32] = L"";
        if (fh != NULL)
            GetClassNameW(fh, cls, _countof(cls));
        if (_wcsicmp(cls, L"Edit") == 0)
            SendMessageW(fh, EM_SETSEL, 0, -1);
        else
        {
            CGcList* lists[] = {&History.List, &Changed.List, &StagedList.List, &UnstagedList.List};
            for (CGcList* l : lists)
                if (l->HWindow == fh)
                    l->SelectAll();
        }
        return;
    }
    case CM_FIND:
        if (repo == nullptr)
            return;
        SetView(1);
        SetFocus(History.JumpEdit);
        SendMessageW(History.JumpEdit, EM_SETSEL, 0, -1);
        return;
    case CM_OPTIONS:
    {
        CGcConfig before = GcConfigGet();
        GcOptionsDialog(HWindow);
        CGcConfig after = GcConfigGet();
        GcPostMainRequest(gmrSaveConfig, std::wstring());
        GcBroadcast(WM_GC_THEMECHANGED, 0, 0);
        if (repo != nullptr && (before.Options.HistoryCap != after.Options.HistoryCap || before.Options.CommitDate != after.Options.CommitDate ||
                                before.Options.RelativeDates != after.Options.RelativeDates))
            Refresh(repo, true);
        return;
    }

    // --- View ---
    case CM_FILESTATUS:
        SetView(0);
        return;
    case CM_HISTORY:
        SetView(1);
        return;
    case CM_REFRESH:
    case CM_B_RELOAD:
        if (repo != nullptr)
            Refresh(repo, true);
        return;
    case CM_SHOWREMOTES:
    case CM_DATEORDER:
    case CM_ANCESTORORDER:
    case CM_FIRSTPARENT:
    case CM_SHOWTAGS:
    case CM_ALLBRANCHES:
    case CM_CURRENTBRANCH:
    {
        CGcRepoSettings& s = repo->Settings;
        switch (id)
        {
        case CM_SHOWREMOTES:
            s.ShowRemotes = !s.ShowRemotes;
            break;
        case CM_DATEORDER:
            s.Order = 0;
            break;
        case CM_ANCESTORORDER:
            s.Order = 1;
            break;
        case CM_FIRSTPARENT:
            s.FirstParent = !s.FirstParent;
            break;
        case CM_SHOWTAGS:
            s.ShowTags = !s.ShowTags;
            break;
        case CM_ALLBRANCHES:
            s.BranchScope = 0;
            break;
        case CM_CURRENTBRANCH:
            s.BranchScope = 1;
            break;
        }
        GcSaveRepoSettings(repo);
        History.UpdateFilterBar();
        Layout();
        LoadHistory(repo);
        return;
    }
    case CM_SIDEBAR:
        SidebarVisible = !SidebarVisible;
        ApplyView();
        SaveWindowState();
        return;
    case CM_TBLABELS:
    {
        bool on = !GcConfigGet().Window.ToolbarLabels;
        GcConfigChange([&](CGcConfig& c)
                       { c.Window.ToolbarLabels = on; });
        Toolbar.Labels = on;
        Toolbar.Relayout();
        Layout();
        return;
    }
    case CM_COMMANDLOG:
        GcShowCommandLog(this);
        return;

    // --- Tools / Help ---
    case CM_DETECTGIT:
    {
        Progress(IDS_OP_REFRESH, std::wstring(), -1);
        auto g = std::make_shared<CGcGitInfo>();
        GcAsync(
            HWindow, [g]()
            { *g = GcDetectGit(true); },
            [this, g]()
            {
                EndProgress();
                UpdateStatusBar();
                if (g->State == ggsOk)
                    ShowInfo(GcFormatStr(IDS_ST_GIT, GcW(g->Version.Text).c_str()) + L"\n" +
                             (g->Lfs.Valid ? GcFormatStr(IDS_ST_LFS, GcW(g->Lfs.Text).c_str()) : GcStr(IDS_ST_NOLFS)));
                else
                    GcNoGitDialog(this, *g);
            });
        return;
    }
    case CM_HELP:
    case CM_HELPF1:
        if (!SalamanderGeneral->OpenHtmlHelp(HWindow, HHCDisplayTOC, 0, TRUE))
            ShowInfo(GcStr(IDS_L_HELPMISSING));
        return;
    case CM_GITDOCS:
    case CM_LFSDOCS:
        ShellExecuteW(HWindow, L"open", GcStr(id == CM_GITDOCS ? IDS_L_GITLINK : IDS_L_LFSLINK).c_str(), NULL, NULL, SW_SHOWNORMAL);
        return;
    case CM_ABOUT:
        GcAboutDialog(HWindow);
        return;
    }

    if (repo == nullptr)
        return;
    bool busy = repo->BusyOp != 0;

    switch (id)
    {
    // --- bands ---
    case CM_B_DISMISS:
        if (!BannerKey.empty())
            repo->Banners.push_back(BannerKey);
        UpdateBanner();
        return;
    case CM_B_CREATEBRANCH:
        CtxOid = repo->HeadOid;
        OnCommand(CM_BRANCHHERE, NULL, 0);
        return;
    case CM_B_OPTIMIZE:
        OnCommand(CM_OPTIMIZE, NULL, 0);
        return;
    case CM_B_DETAILS:
    {
        CGcForm form;
        form.Title = GcStr(IDS_P_DETAILS);
        form.WidthDip = 640;
        std::wstring t;
        for (wchar_t c : ErrorText)
        {
            if (c == L'\n')
                t += L"\r\n";
            else if (c != L'\r')
                t += c;
        }
        int ed = form.AddMultiEdit(std::wstring(), t, 14);
        form.Fields[ed].Mono = true;
        form.AddButton(IDOK, GcStr(IDS_P_CLOSE));
        form.AddButton(100, GcStr(IDS_P_COPY));
        std::wstring copy = t;
        form.Validate = [copy](CGcForm& fm, int b)
        {
            if (b == 100)
            {
                GcCopyText(fm.Hwnd, copy);
                return false;
            }
            return true;
        };
        CGcModalScope modal;
        form.Show(HWindow);
        return;
    }
    case CM_B_COPYERROR:
        GcCopyText(HWindow, ErrorText);
        return;
    case CM_B_CANCEL:
        if (CloneCancel)
            CloneCancel->Cancel();
        if (repo != nullptr && repo->OpCancel)
            repo->OpCancel->Cancel();
        return;
    case CM_B_CLOSEPANEL:
    case CM_ESCAPE:
        if (id == CM_ESCAPE && busy && repo->OpCancel)
        {
            repo->OpCancel->Cancel();
            return;
        }
        if (ErrorShown)
        {
            ErrorShown = false;
            EndProgress();
        }
        return;
    case CM_B_SHOWONLY:
    {
        static const int shows[] = {IDS_S_PENDING, IDS_S_CONFLICTS, IDS_S_UNTRACKED, IDS_S_IGNORED, IDS_S_ALL, IDS_S_MODIFIED};
        HMENU m = CreatePopupMenu();
        for (int i = 0; i < 6; i++)
            GcMenuAdd(m, 1 + i, GcStr(shows[i]), true, StatusShow == i, true);
        POINT pt = GcDropPoint(this, from, id);
        int cmd = GcTrackMenu(m, HWindow, pt.x, pt.y);
        DestroyMenu(m);
        if (cmd > 0)
        {
            StatusShow = cmd - 1;
            UpdateStatusFilterBar();
            RebuildStatusLists();
        }
        return;
    }
    case CM_B_BRANCHSCOPE:
    {
        HMENU m = CreatePopupMenu();
        GcMenuAdd(m, CM_ALLBRANCHES, GcStr(IDS_H_ALLBRANCHES), true, repo->Settings.BranchScope == 0, true);
        GcMenuAdd(m, CM_CURRENTBRANCH, GcStr(IDS_H_CURRENTBRANCH), true, repo->Settings.BranchScope == 1, true);
        POINT pt = GcDropPoint(this, from, id);
        int cmd = GcTrackMenu(m, HWindow, pt.x, pt.y);
        DestroyMenu(m);
        if (cmd != 0)
            OnCommand(cmd, NULL, 0);
        return;
    }
    case CM_B_ORDER:
    {
        HMENU m = CreatePopupMenu();
        GcMenuAdd(m, CM_DATEORDER, GcStr(IDS_H_DATEORDER), true, repo->Settings.Order == 0, true);
        GcMenuAdd(m, CM_ANCESTORORDER, GcStr(IDS_H_ANCESTORORDER), true, repo->Settings.Order == 1, true);
        GcMenuAddSep(m);
        GcMenuAdd(m, CM_FIRSTPARENT, GcStr(IDS_H_FIRSTPARENT), true, repo->Settings.FirstParent != FALSE);
        GcMenuAdd(m, CM_SHOWTAGS, GcStr(IDS_H_SHOWTAGS), true, repo->Settings.ShowTags != FALSE);
        GcMenuAdd(m, CM_SHOWREMOTES, GcStr(IDS_H_SHOWREMOTES), true, repo->Settings.ShowRemotes != FALSE);
        POINT pt = GcDropPoint(this, from, id);
        int cmd = GcTrackMenu(m, HWindow, pt.x, pt.y);
        DestroyMenu(m);
        if (cmd != 0)
            OnCommand(cmd, NULL, 0);
        return;
    }
    case CM_B_AMEND:
        CommitAmend = !CommitAmend;
        repo->Amend = CommitAmend;
        if (CommitAmend && GetWindowTextLengthW(CommitEdit) == 0 && !repo->HeadOid.empty())
        {
            // the last commit's message, to edit
            int tid = repo->Id;
            CGcRepoCtx ctx = repo->Ctx();
            auto msg = std::make_shared<std::string>();
            GcAsync(
                HWindow,
                [ctx, msg]()
                {
                    CGcResult r = GcRun(ctx.Make({L"log", L"-1", L"--format=%B", L"HEAD"}));
                    if (r.Ok())
                        *msg = r.Out;
                },
                [this, tid, msg]()
                {
                    CGcTabRepo* t = TabById(tid);
                    if (t == nullptr || t != Repo() || !CommitAmend || GetWindowTextLengthW(CommitEdit) != 0)
                        return;
                    std::string m = *msg;
                    while (!m.empty() && (m.back() == '\n' || m.back() == '\r'))
                        m.pop_back();
                    std::wstring w;
                    for (wchar_t c : GcW(m))
                    {
                        if (c == L'\n')
                            w += L"\r\n";
                        else if (c != L'\r')
                            w += c;
                    }
                    SetWindowTextW(CommitEdit, w.c_str());
                });
        }
        UpdateCommitBar();
        return;
    case CM_B_PUSHAFTER:
        CommitPush = !CommitPush;
        repo->Settings.PushAfterCommit = CommitPush;
        GcSaveRepoSettings(repo);
        UpdateCommitBar();
        return;
    case CM_B_COMMITOPTS:
    {
        HMENU m = CreatePopupMenu();
        GcMenuAdd(m, 1, GcStr(IDS_S_SIGNOFF), true, CommitSignOff);
        GcMenuAdd(m, 2, GcStr(IDS_S_NOVERIFY), !repo->Untrusted, CommitNoVerify);
        GcMenuAddSep(m);
        GcMenuAdd(m, 3, GcStr(IDS_S_RESETAUTHOR));
        POINT pt = GcDropPoint(this, from, id);
        int cmd = GcTrackMenu(m, HWindow, pt.x, pt.y);
        DestroyMenu(m);
        if (cmd == 1)
        {
            CommitSignOff = !CommitSignOff;
            repo->Settings.SignOff = CommitSignOff;
            GcSaveRepoSettings(repo);
        }
        else if (cmd == 2)
            CommitNoVerify = !CommitNoVerify;
        else if (cmd == 3)
            OnCommand(CM_B_IDENTITY, NULL, 0);
        UpdateCommitBar();
        return;
    }
    case CM_B_IDENTITY:
        if (GcIdentityDialog(this))
            Refresh(repo, false);
        return;
    case CM_B_LOADMORE:
        LoadMoreHistory();
        return;
    case CM_B_STAGEALL_S:
        OnCommand(CM_STAGEALL, NULL, 0);
        return;
    case CM_B_UNSTAGEALL_S:
        OnCommand(CM_UNSTAGEALL, NULL, 0);
        return;
    case CM_B_STAGESEL_S:
        FilesFocus = &UnstagedList;
        if (UnstagedList.Selected().empty())
            SetFocus(UnstagedList.List.HWindow);
        else
            OnCommand(CM_STAGE, NULL, 0);
        return;
    case CM_B_UNSTAGESEL_S:
        FilesFocus = &StagedList;
        if (StagedList.Selected().empty())
            SetFocus(StagedList.List.HWindow);
        else
            OnCommand(CM_UNSTAGE, NULL, 0);
        return;
    case CM_B_LFSINSTALL:
        OnCommand(CM_LFS_INSTALLREPO, NULL, 0);
        return;
    case CM_TB_MORE:
    {
        HMENU m = CreatePopupMenu();
        for (int fid : Toolbar.FoldedIds())
            if (CGcToolButton* b = Toolbar.Find(fid))
                GcMenuAdd(m, fid, b->Label, CmdEnabled(fid));
        POINT pt;
        GetCursorPos(&pt);
        int cmd = GcTrackMenu(m, HWindow, pt.x, pt.y);
        DestroyMenu(m);
        if (cmd != 0)
            OnCommand(cmd, NULL, 0);
        return;
    }
    case CM_TB_SETTINGS:
        OnCommand(CM_REPOSETTINGS, NULL, 0);
        return;

    // --- navigation ---
    case CM_NAV_PARENT:
    case CM_NAV_CHILD:
    {
        std::string oid = repo->FocusOid;
        const CSalGitLogRecord* c = GcCommitOf(repo, oid);
        if (c == nullptr)
            return;
        if (id == CM_NAV_PARENT)
        {
            if (!c->Parents.empty())
                NavigateTo(c->Parents.front());
            return;
        }
        int row = repo->Graph->RowOf(oid);
        for (int i = row - 1; i >= 0; i--)
            for (const std::string& p : repo->Commits[i].Parents)
                if (p == oid)
                {
                    NavigateTo(repo->Commits[i].Oid);
                    return;
                }
        return;
    }
    case CM_NAV_BACK:
        if (!repo->NavBack.empty())
        {
            std::string oid = repo->NavBack.back();
            repo->NavBack.pop_back();
            if (!repo->FocusOid.empty())
                repo->NavForward.push_back(repo->FocusOid);
            NavigateTo(oid, false);
        }
        return;
    case CM_NAV_FORWARD:
        if (!repo->NavForward.empty())
        {
            std::string oid = repo->NavForward.back();
            repo->NavForward.pop_back();
            if (!repo->FocusOid.empty())
                repo->NavBack.push_back(repo->FocusOid);
            NavigateTo(oid, false);
        }
        return;
    case CM_NEXTTAB:
    case CM_PREVTAB:
        if (Tabs.size() > 1)
        {
            int n = (int)Tabs.size();
            ActivateTab((Active + (id == CM_NEXTTAB ? 1 : n - 1)) % n);
        }
        return;
    case CM_NEXTPANE:
    case CM_PREVPANE:
        FocusNextPane(id == CM_PREVPANE);
        return;
    case CM_FOCUSCOMMIT:
        if (!repo->IsBare())
        {
            SetView(0);
            SetFocus(CommitEdit);
        }
        return;

    // --- Repository ---
    case CM_SHOWINPANEL:
        GcPostMainRequest(gmrShowInPanel, repo->Paths.TopLevel);
        return;
    case CM_EXPLORER:
        ShellExecuteW(HWindow, L"open", repo->Paths.TopLevel.c_str(), NULL, NULL, SW_SHOWNORMAL);
        return;
    case CM_TERMINAL:
        OpenTerminal();
        return;
    case CM_OPENCONTAINING:
        if (!repo->Paths.SuperProject.empty())
            OpenPath(repo->Paths.SuperProject, true);
        return;
    case CM_REPOSETTINGS:
        GcRepoSettingsDialog(this);
        return;
    case CM_OPTIMIZE:
        if (GcAsk(this, GcStr(IDS_Q_OPTIMIZE), IDS_BTN_RUN))
            GcSimpleJob(this, IDS_OP_OPTIMIZE, {L"commit-graph", L"write", L"--reachable", L"--changed-paths"});
        return;
    case CM_REMOTESTATUS:
    {
        std::vector<std::wstring> a = {L"fetch", L"--all", L"--progress"};
        if (GcConfigGet().Options.FetchPrune)
            a.push_back(L"--prune");
        GcSimpleJob(this, IDS_OP_FETCH, a, gccNetwork, std::string(), true);
        return;
    }
    case CM_FETCH:
    {
        CGcFetchReq r;
        r.Remote = GcDefaultRemote(repo);
        r.Prune = GcConfigGet().Options.FetchPrune != FALSE;
        if (!GcConfigGet().Options.QuickSync && !GcFetchDialog(this, &r))
            return;
        std::vector<std::wstring> a = {L"fetch", L"--progress"};
        if (r.Prune)
            a.push_back(L"--prune");
        if (r.Tags)
            a.push_back(L"--tags");
        if (r.Remote.empty())
            a.push_back(L"--all");
        else
        {
            a.push_back(L"--end-of-options");
            a.push_back(GcW(r.Remote));
        }
        GcSimpleJob(this, IDS_OP_FETCH, a, gccNetwork, std::string(), true);
        return;
    }
    case CM_PULL:
    {
        CGcPullReq r;
        r.Remote = GcDefaultRemote(repo);
        r.Mode = repo->Settings.PullMode;
        r.Stash = repo->Settings.StashBeforePull != FALSE;
        if (!GcConfigGet().Options.QuickSync || repo->Upstream.empty())
        {
            if (!GcPullDialog(this, &r))
                return;
            repo->Settings.PullMode = r.Mode;
            repo->Settings.StashBeforePull = r.Stash;
            GcSaveRepoSettings(repo);
        }
        if (r.Mode == 1 && GcProtectedRefused(this, repo, repo->HeadBranch))
            return;
        CGcJob job;
        job.OpId = IDS_OP_PULL;
        job.Op = "pull";
        job.Class = gccNetwork;
        job.RefreshHistory = true;
        bool dirty = false;
        for (const CSalGitStatusEntry& e : repo->Status.Entries)
            if (e.Kind != sgskIgnored && e.Kind != sgskUntracked)
                dirty = true;
        if (r.Stash && dirty)
        {
            CGcJobStep s;
            s.Args = {L"stash", L"push", L"-m", L"Tandem Commander: before pull"};
            job.Steps.push_back(s);
        }
        CGcJobStep p;
        p.Args = {L"pull", L"--progress", L"--no-edit"};
        p.Args.push_back(r.Mode == 1 ? L"--rebase" : r.Mode == 2 ? L"--ff-only"
                                                                 : L"--no-rebase");
        if (!r.Remote.empty())
        {
            p.Args.push_back(GcW(r.Remote));
            if (!r.Branch.empty())
                p.Args.push_back(GcW(r.Branch));
        }
        p.Env.push_back({L"GIT_EDITOR", L"true"});
        job.Steps.push_back(p);
        if (r.Stash && dirty)
        {
            CGcJobStep s;
            s.Args = {L"stash", L"pop"};
            job.Steps.push_back(s);
        }
        job.After = GcConflictsAreState(this);
        GcRunJob(this, job);
        return;
    }
    case CM_PUSH:
    {
        std::string branch = repo->HeadBranch;
        if (!CtxRef.empty() && CtxRef.compare(0, 11, "refs/heads/") == 0)
            branch = CtxRef.substr(11);
        CGcPushReq r;
        r.Remote = GcDefaultRemote(repo);
        r.Branch = branch;
        r.RemoteBranch = branch;
        const CSalGitRef* lr = repo->FindRef("refs/heads/" + branch);
        r.SetUpstream = lr == nullptr || lr->Upstream.empty();
        bool quick = GcConfigGet().Options.QuickSync && lr != nullptr && !lr->Upstream.empty() && branch == repo->HeadBranch;
        if (!quick && !GcPushDialog(this, branch, &r))
            return;
        if (r.Force && GcProtectedRefused(this, repo, r.Branch))
            return;
        std::vector<std::wstring> a = {L"push", L"--progress"};
        if (r.SetUpstream)
            a.push_back(L"--set-upstream");
        if (r.Tags)
            a.push_back(L"--follow-tags");
        if (r.Force)
            a.push_back(L"--force-with-lease");
        if (!quick)
        {
            a.push_back(L"--end-of-options");
            a.push_back(GcW(r.Remote));
            if (!r.Branch.empty())
                a.push_back(GcW("refs/heads/" + r.Branch + ":refs/heads/" + (r.RemoteBranch.empty() ? r.Branch : r.RemoteBranch)));
        }
        GcSimpleJob(this, IDS_OP_PUSH, a, gccNetwork, std::string(), true);
        return;
    }
    case CM_BRANCH:
    case CM_BRANCHHERE:
    {
        std::string start = id == CM_BRANCHHERE ? GcCommandOid(this, repo) : std::string();
        std::wstring startText = start.empty() ? (repo->HeadBranch.empty() ? L"HEAD" : GcW(repo->HeadBranch)) : GcW(start.substr(0, 7));
        if (const CSalGitLogRecord* c = start.empty() ? nullptr : GcCommitOf(repo, start))
            startText += L"  " + GcW(c->Subject);
        CGcBranchReq r;
        if (!GcBranchDialog(this, start, startText, &r))
            return;
        CGcJob job;
        job.OpId = IDS_OP_BRANCH;
        job.Op = r.Checkout ? "checkout" : "branch-create";
        job.RefreshHistory = true;
        CGcJobStep s;
        if (r.Checkout)
            s.Args = {L"switch", L"-c", GcW(r.Name)};
        else
            s.Args = {L"branch", GcW(r.Name)};
        if (!r.Start.empty())
            s.Args.push_back(GcW(r.Start));
        job.Steps.push_back(s);
        GcRunJob(this, job);
        return;
    }
    case CM_CHECKOUT:
    {
        std::string ref;
        if (!GcPickRefDialog(this, IDS_OP_CHECKOUT, IDS_L_PICKCHECKOUT, 1 | 2 | 4, &ref))
            return;
        CtxRef = ref;
        if (ref.compare(0, 13, "refs/remotes/") == 0)
            OnCommand(CM_CHECKOUTREMOTE, NULL, 0);
        else
            OnCommand(CM_CHECKOUTREF, NULL, 0);
        return;
    }
    case CM_CHECKOUTREF:
    {
        std::string ref = CtxRef;
        if (ref.compare(0, 11, "refs/heads/") == 0)
        {
            GcCheckoutJob(this, {L"switch", L"--no-guess", GcW(ref.substr(11))});
            return;
        }
        if (ref.compare(0, 13, "refs/remotes/") == 0)
        {
            OnCommand(CM_CHECKOUTREMOTE, NULL, 0);
            return;
        }
        if (ref.compare(0, 10, "refs/tags/") == 0)
        {
            if (!GcAsk(this, GcFormatStr(IDS_Q_DETACH, GcW(ref.substr(10)).c_str()), IDS_BTN_RUN))
                return;
            GcCheckoutJob(this, {L"switch", L"--detach", GcW(ref)});
        }
        return;
    }
    case CM_CHECKOUTCOMMIT:
    {
        std::string oid = GcCommandOid(this, repo);
        if (oid.empty())
            return;
        // a commit with exactly one local branch at it checks out the branch (SourceTree)
        std::vector<std::string> branches;
        for (const CSalGitRef& r : repo->Refs)
            if (r.Kind == sgrkLocal && r.Target == oid)
                branches.push_back(r.Name);
        if (branches.size() == 1)
        {
            GcCheckoutJob(this, {L"switch", L"--no-guess", GcW(branches.front())});
            return;
        }
        if (!GcAsk(this, GcFormatStr(IDS_Q_DETACH, GcW(oid.substr(0, 7)).c_str()), IDS_BTN_RUN))
            return;
        GcCheckoutJob(this, {L"switch", L"--detach", GcW(oid)});
        return;
    }
    case CM_CHECKOUTREMOTE:
    {
        std::string ref = CtxRef; // refs/remotes/origin/feature/x
        if (ref.compare(0, 13, "refs/remotes/") != 0)
            return;
        std::string rest = ref.substr(13), local = rest;
        for (const std::string& rm : repo->Remotes)
            if (rest.compare(0, rm.size() + 1, rm + "/") == 0)
                local = rest.substr(rm.size() + 1);
        // a local branch that already tracks it: switch to it
        for (const CSalGitRef& r : repo->Refs)
            if (r.Kind == sgrkLocal && r.Upstream == ref)
            {
                GcCheckoutJob(this, {L"switch", L"--no-guess", GcW(r.Name)});
                return;
            }
        std::string name;
        if (!GcNameDialog(this, IDS_M_CHECKOUTREMOTE, IDS_L_LOCALNAME, local, &name))
            return;
        GcCheckoutJob(this, {L"switch", L"-c", GcW(name), L"--track", GcW(ref)});
        return;
    }
    case CM_TRACKREMOTE:
    {
        std::string branch = CtxRef.compare(0, 11, "refs/heads/") == 0 ? CtxRef.substr(11) : repo->HeadBranch;
        std::string ref;
        if (branch.empty() || !GcPickRefDialog(this, IDS_M_TRACKREMOTE, IDS_L_PICKUPSTREAM, 2, &ref))
            return;
        GcSimpleJob(this, IDS_OP_CONFIG, {L"branch", L"--set-upstream-to=" + GcW(GcShortRef(ref)), GcW(branch)});
        return;
    }
    case CM_MERGE:
    case CM_MERGEINTO:
    {
        std::string target = id == CM_MERGEINTO ? GcContextTarget(this) : std::string();
        if (target.empty() && !GcPickRefDialog(this, IDS_OP_MERGE, IDS_L_PICKMERGE, 1 | 2 | 4, &target))
            return;
        std::wstring into = repo->HeadBranch.empty() ? L"HEAD" : GcW(repo->HeadBranch);
        if (!GcAsk(this, GcFormatStr(IDS_Q_MERGE, GcTargetText(target).c_str(), into.c_str()), IDS_BTN_MERGE))
            return;
        CGcJob job;
        job.OpId = IDS_OP_MERGE;
        job.Op = "merge";
        job.RefreshHistory = true;
        CGcJobStep s;
        s.Args = {L"merge", L"--no-edit", L"--end-of-options", GcW(target)};
        s.Env.push_back({L"GIT_EDITOR", L"true"});
        job.Steps.push_back(s);
        job.After = GcConflictsAreState(this);
        GcRunJob(this, job);
        return;
    }
    case CM_REBASE:
    case CM_REBASEONTO:
    {
        std::string target = id == CM_REBASEONTO ? GcContextTarget(this) : std::string();
        if (target.empty() && !GcPickRefDialog(this, IDS_OP_REBASE, IDS_L_PICKREBASE, 1 | 2 | 4, &target))
            return;
        if (repo->HeadBranch.empty() || GcProtectedRefused(this, repo, repo->HeadBranch))
            return;
        std::wstring b = GcW(repo->HeadBranch), t = GcTargetText(target);
        if (!GcAsk(this, GcFormatStr(IDS_Q_REBASE, b.c_str(), t.c_str()), IDS_BTN_REBASE, 2))
            return;
        CGcJob job;
        job.OpId = IDS_OP_REBASE;
        job.Op = "rebase";
        job.RefreshHistory = true;
        CGcJobStep s;
        s.Args = {L"rebase", L"--end-of-options", GcW(target)};
        s.Env.push_back({L"GIT_EDITOR", L"true"});
        job.Steps.push_back(s);
        job.After = GcConflictsAreState(this);
        GcRunJob(this, job);
        return;
    }
    case CM_TAG:
    case CM_TAGHERE:
    {
        std::string target = id == CM_TAGHERE ? GcCommandOid(this, repo) : repo->HeadOid;
        if (target.empty())
            return;
        std::wstring tt = GcW(target.substr(0, 7));
        if (const CSalGitLogRecord* c = GcCommitOf(repo, target))
            tt += L"  " + GcW(c->Subject);
        CGcTagReq r;
        if (!GcTagDialog(this, tt, &r))
            return;
        CGcJob job;
        job.OpId = IDS_OP_TAG;
        job.Op = "tag-create";
        job.Class = r.Push ? gccNetwork : gccWrite;
        job.RefreshHistory = true;
        CGcJobStep s;
        if (r.Message.empty())
            s.Args = {L"tag", L"--end-of-options", GcW(r.Name), GcW(target)};
        else
        {
            s.Args = {L"tag", L"-a", L"-F", L"-", L"--end-of-options", GcW(r.Name), GcW(target)};
            s.HasStdin = true;
            s.Stdin = r.Message + "\n";
        }
        job.Steps.push_back(s);
        std::string remote = GcDefaultRemote(repo);
        if (r.Push && !remote.empty())
        {
            CGcJobStep p;
            p.Args = {L"push", L"--progress", L"--end-of-options", GcW(remote), GcW("refs/tags/" + r.Name)};
            job.Steps.push_back(p);
        }
        GcRunJob(this, job);
        return;
    }
    case CM_STASH:
    {
        CGcStashReq r;
        if (!GcStashDialog(this, &r))
            return;
        std::vector<std::wstring> a = {L"stash", L"push"};
        if (r.KeepIndex)
            a.push_back(L"--keep-index");
        if (r.Untracked)
            a.push_back(L"--include-untracked");
        if (!r.Message.empty())
        {
            a.push_back(L"-m");
            a.push_back(GcW(r.Message));
        }
        GcSimpleJob(this, IDS_OP_STASH, a, gccWrite, std::string(), true);
        return;
    }
    case CM_STASHAPPLY:
    case CM_STASHPOP:
    {
        std::string ref = CtxRef;
        if (ref.empty() && !repo->Stashes.empty())
            ref = repo->Stashes.front().Ref;
        if (ref.empty())
            return;
        CGcJob job;
        job.OpId = IDS_OP_STASHAPPLY;
        job.RefreshHistory = true;
        CGcJobStep s;
        s.Args = {L"stash", id == CM_STASHPOP ? L"pop" : L"apply", GcW(ref)};
        job.Steps.push_back(s);
        job.After = GcConflictsAreState(this);
        GcRunJob(this, job);
        return;
    }
    case CM_STASHDROP:
    {
        const CSalGitStash* st = nullptr;
        for (const CSalGitStash& s : repo->Stashes)
            if (s.Ref == CtxRef)
                st = &s;
        if (st == nullptr)
            return;
        std::wstring name = GcW(st->Ref + "  " + st->Message);
        if (!GcAsk(this, GcFormatStr(IDS_Q_DROPSTASH, name.c_str()), IDS_BTN_DELETE, 2))
            return;
        CGcJob job;
        job.OpId = IDS_OP_STASHDROP;
        job.Op = "stash-drop";
        job.Summary = st->Message;
        job.Snapshot = st->Oid;
        job.RefreshHistory = true;
        CGcJobStep s;
        s.Args = {L"stash", L"drop", GcW(st->Ref)};
        job.Steps.push_back(s);
        GcRunJob(this, job);
        return;
    }
    case CM_RENAMEBRANCH:
    {
        if (CtxRef.compare(0, 11, "refs/heads/") != 0)
            return;
        std::string old = CtxRef.substr(11), name;
        if (GcProtectedRefused(this, repo, old))
            return;
        if (!GcNameDialog(this, IDS_OP_RENAMEBRANCH, IDS_L_NEWNAME, old, &name) || name == old)
            return;
        GcSimpleJob(this, IDS_OP_RENAMEBRANCH, {L"branch", L"-m", GcW(old), GcW(name)}, gccWrite, std::string(), true);
        return;
    }
    case CM_DELETEBRANCH:
    {
        if (CtxRef.compare(0, 11, "refs/heads/") != 0)
            return;
        std::string name = CtxRef.substr(11);
        if (name == repo->HeadBranch || GcProtectedRefused(this, repo, name))
            return;
        if (!GcAsk(this, GcFormatStr(IDS_Q_DELETEBRANCH, GcW(name).c_str()), IDS_BTN_DELETE, 2))
            return;
        CGcJob job;
        job.OpId = IDS_OP_DELETEBRANCH;
        job.Op = "branch-delete";
        job.RefreshHistory = true;
        CGcJobStep s;
        s.Args = {L"branch", L"-d", GcW(name)};
        job.Steps.push_back(s);
        job.After = [this, name](const CGcResult& r)
        {
            if (r.Ok() || r.Err.find("not fully merged") == std::string::npos)
                return false;
            if (!GcAsk(this, GcFormatStr(IDS_Q_DELETEUNMERGED, GcW(name).c_str()), IDS_BTN_FORCEDELETE, 2))
                return true;
            CGcJob j2;
            j2.OpId = IDS_OP_DELETEBRANCH;
            j2.Op = "branch-delete";
            j2.RefreshHistory = true;
            CGcJobStep s2;
            s2.Args = {L"branch", L"-D", GcW(name)};
            j2.Steps.push_back(s2);
            auto* fn = new std::function<void()>([this, j2]()
                                                 { GcRunJob(this, j2); });
            if (!PostMessageW(HWindow, WM_GC_ASYNC, 0, (LPARAM)fn))
                delete fn;
            return true;
        };
        GcRunJob(this, job);
        return;
    }
    case CM_DELETETAG:
    {
        if (CtxRef.compare(0, 10, "refs/tags/") != 0)
            return;
        std::string name = CtxRef.substr(10), remote = GcDefaultRemote(repo);
        CGcForm form;
        form.Title = GcStr(IDS_OP_DELETETAG);
        form.IconKind = 2;
        form.AddText(GcFormatStr(IDS_Q_DELETETAG, GcW(name).c_str()));
        int chk = -1;
        if (!remote.empty())
            chk = form.AddCheck(GcFormatStr(IDS_Q_DELETEREMOTETAG, GcW(remote).c_str()), false);
        form.AddButton(IDOK, GcStr(IDS_BTN_DELETE));
        form.AddButton(IDCANCEL, GcStr(IDS_BTN_CANCEL));
        {
            CGcModalScope modal;
            if (form.Show(HWindow) != IDOK)
                return;
        }
        bool alsoRemote = chk >= 0 && form.Checked(chk);
        CGcJob job;
        job.OpId = IDS_OP_DELETETAG;
        job.Op = "tag-delete";
        job.Class = alsoRemote ? gccNetwork : gccWrite;
        job.RefreshHistory = true;
        CGcJobStep s;
        s.Args = {L"tag", L"-d", GcW(name)};
        job.Steps.push_back(s);
        if (alsoRemote)
        {
            CGcJobStep p;
            p.Args = {L"push", L"--progress", L"--end-of-options", GcW(remote), GcW(":refs/tags/" + name)};
            job.Steps.push_back(p);
        }
        GcRunJob(this, job);
        return;
    }
    case CM_PUSHTAG:
    {
        std::string remote = GcDefaultRemote(repo);
        if (CtxRef.compare(0, 10, "refs/tags/") != 0 || remote.empty())
            return;
        GcSimpleJob(this, IDS_OP_PUSH, {L"push", L"--progress", L"--end-of-options", GcW(remote), GcW(CtxRef)}, gccNetwork);
        return;
    }
    case CM_DELETEREMOTEBRANCH:
    {
        if (CtxRef.compare(0, 13, "refs/remotes/") != 0)
            return;
        std::string rest = CtxRef.substr(13), remote, branch;
        for (const std::string& rm : repo->Remotes)
            if (rest.compare(0, rm.size() + 1, rm + "/") == 0)
            {
                remote = rm;
                branch = rest.substr(rm.size() + 1);
            }
        if (remote.empty() || GcProtectedRefused(this, repo, branch))
            return;
        if (!GcAsk(this, GcFormatStr(IDS_Q_DELETEREMOTEBRANCH, GcW(branch).c_str(), GcW(remote).c_str()), IDS_BTN_DELETE, 2))
            return;
        GcSimpleJob(this, IDS_OP_DELETEBRANCH, {L"push", L"--progress", L"--end-of-options", GcW(remote), GcW(":refs/heads/" + branch)},
                    gccNetwork, std::string(), true);
        return;
    }
    case CM_RESET:
    case CM_RESETTO:
    {
        std::string oid = GcCommandOid(this, repo);
        if (oid.empty())
        {
            ShowInfo(GcStr(IDS_L_PICKRESET));
            SetView(1);
            return;
        }
        std::wstring branch = repo->HeadBranch.empty() ? L"HEAD" : GcW(repo->HeadBranch);
        std::wstring target = GcW(oid.substr(0, 7));
        if (const CSalGitLogRecord* c = GcCommitOf(repo, oid))
            target += L"  " + GcW(c->Subject);
        int mode = GcResetDialog(this, branch, target);
        if (mode < 0)
            return;
        if (mode != 0 && GcProtectedRefused(this, repo, repo->HeadBranch))
            return;
        static const WCHAR* modes[] = {L"--soft", L"--mixed", L"--keep", L"--hard"};
        CGcJob job;
        job.OpId = IDS_OP_RESET;
        job.Op = "reset";
        job.RefreshHistory = true;
        if (mode == 3)
            for (const CSalGitStatusEntry& e : repo->Status.Entries)
                if (e.Kind != sgskIgnored && e.Kind != sgskUntracked && (e.WorktreeState != '.' || e.IndexState != '.'))
                    job.SnapshotPaths.push_back(e.Path);
        CGcJobStep s;
        s.Args = {L"reset", modes[mode], GcW(oid)};
        job.Steps.push_back(s);
        GcRunJob(this, job);
        return;
    }
    case CM_CHERRYPICK:
    {
        std::vector<std::string> oids;
        std::vector<int> sel = History.List.Selection();
        for (auto it = sel.rbegin(); it != sel.rend(); ++it) // oldest first
        {
            int c = History.CommitRow(*it);
            if (c >= 0 && c < (int)repo->Commits.size())
                oids.push_back(repo->Commits[c].Oid);
        }
        if (oids.empty() && !CtxOid.empty())
            oids.push_back(CtxOid);
        if (oids.empty())
            return;
        std::wstring b = repo->HeadBranch.empty() ? L"HEAD" : GcW(repo->HeadBranch);
        if (!GcAsk(this, GcFormatStr(IDS_Q_CHERRYPICK, (int)oids.size(), b.c_str()), IDS_BTN_RUN))
            return;
        CGcJob job;
        job.OpId = IDS_OP_CHERRYPICK;
        job.Op = "cherry-pick";
        job.RefreshHistory = true;
        CGcJobStep s;
        s.Args = {L"cherry-pick"};
        for (const std::string& o : oids)
        {
            const CSalGitLogRecord* c = GcCommitOf(repo, o);
            if (c != nullptr && c->Parents.size() > 1)
            {
                s.Args.push_back(L"-m");
                s.Args.push_back(L"1");
                break;
            }
        }
        for (const std::string& o : oids)
            s.Args.push_back(GcW(o));
        s.Env.push_back({L"GIT_EDITOR", L"true"});
        job.Steps.push_back(s);
        job.After = GcConflictsAreState(this);
        GcRunJob(this, job);
        return;
    }
    case CM_REVERT:
    {
        std::string oid = GcCommandOid(this, repo);
        if (oid.empty())
            return;
        if (!GcAsk(this, GcFormatStr(IDS_Q_REVERT, GcW(oid.substr(0, 7)).c_str()), IDS_BTN_RUN))
            return;
        CGcJob job;
        job.OpId = IDS_OP_REVERT;
        job.Op = "revert";
        job.RefreshHistory = true;
        CGcJobStep s;
        s.Args = {L"revert", L"--no-edit"};
        const CSalGitLogRecord* c = GcCommitOf(repo, oid);
        if (c != nullptr && c->Parents.size() > 1)
        {
            s.Args.push_back(L"-m");
            s.Args.push_back(L"1");
        }
        s.Args.push_back(GcW(oid));
        s.Env.push_back({L"GIT_EDITOR", L"true"});
        job.Steps.push_back(s);
        job.After = GcConflictsAreState(this);
        GcRunJob(this, job);
        return;
    }
    case CM_COPYSHA:
    case CM_COPYMESSAGE:
    {
        std::vector<std::string> oids;
        for (int row : History.List.Selection())
        {
            int c = History.CommitRow(row);
            if (c >= 0 && c < (int)repo->Commits.size())
                oids.push_back(repo->Commits[c].Oid);
        }
        if (!CtxOid.empty() && std::find(oids.begin(), oids.end(), CtxOid) == oids.end())
            oids = {CtxOid};
        std::wstring t;
        for (const std::string& o : oids)
        {
            if (id == CM_COPYSHA)
                t += GcW(o) + L"\r\n";
            else if (Details.HasCommit && Details.Rec.Oid == o)
                t += GcW(Details.Rec.Body) + L"\r\n";
            else if (const CSalGitLogRecord* c = GcCommitOf(repo, o))
                t += GcW(c->Subject) + L"\r\n";
        }
        if (oids.size() == 1 && t.size() >= 2)
            t.resize(t.size() - 2);
        if (!t.empty())
            GcCopyText(HWindow, t);
        return;
    }
    case CM_SHOWCHANGES:
        SetFocus(Changed.List.HWindow);
        return;

    // --- Actions: commit ---
    case CM_COMMIT:
        CommitNow(false);
        return;
    case CM_STAGEALLCOMMIT:
        CommitNow(true);
        return;

    // --- Actions: files ---
    case CM_STAGE:
    case CM_LFS_TRACKFILE:
    case CM_MARKRESOLVED:
    {
        std::vector<CGcFileItem> files = UnstagedList.Selected();
        if (files.empty() || busy)
            return;
        if (id == CM_LFS_TRACKFILE)
        {
            CGcJob job;
            job.OpId = IDS_OP_LFS;
            for (const CGcFileItem& f : files)
            {
                CGcJobStep s;
                s.Args = {L"lfs", L"track", L"--filename", GcW(f.Path)};
                job.Steps.push_back(s);
            }
            GcRunJob(this, job);
            return;
        }
        if (repo->UsesLfs && !GcDetectGitCached().Lfs.Valid)
        {
            ShowInfo(GcStr(IDS_E_LFSREADONLY));
            return;
        }
        // large files are staged only after a question (FR-079)
        CGcConfig cfg = GcConfigGet();
        unsigned long long threshold = cfg.Options.LargeFileMB * 1024ull * 1024ull;
        for (const CGcFileItem& f : files)
        {
            if (f.Status == 'D' || f.Conflict)
                continue;
            WIN32_FILE_ATTRIBUTE_DATA fa;
            if (!GetFileAttributesExW(AbsPath(f.Path).c_str(), GetFileExInfoStandard, &fa) || (fa.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
                continue;
            unsigned long long size = ((unsigned long long)fa.nFileSizeHigh << 32) | fa.nFileSizeLow;
            if (SalGitWarnLargeFile(size, threshold, f.Lfs, f.Path, repo->Settings.NoLargeWarn))
            {
                WCHAR sz[64];
                swprintf_s(sz, L"%.1f MB", size / 1048576.0);
                CGcForm form;
                form.Title = GcStr(IDS_OP_STAGE);
                form.IconKind = 2;
                form.AddText(GcFormatStr(IDS_Q_LARGEFILE, GcW(f.Path).c_str(), sz));
                form.AddButton(IDOK, GcStr(IDS_BTN_STAGEANYWAY));
                if (GcDetectGitCached().Lfs.Valid)
                    form.AddButton(100, GcStr(IDS_BTN_TRACKLFS));
                form.AddButton(IDCANCEL, GcStr(IDS_BTN_CANCEL));
                int b;
                {
                    CGcModalScope modal;
                    b = form.Show(HWindow);
                }
                if (b == 100)
                {
                    CGcJob job;
                    job.OpId = IDS_OP_LFS;
                    CGcJobStep s;
                    s.Args = {L"lfs", L"track", L"--filename", GcW(f.Path)};
                    job.Steps.push_back(s);
                    job.Steps.push_back(GcPathStep({L"add"}, {".gitattributes", f.Path}));
                    GcRunJob(this, job);
                    return;
                }
                if (b != IDOK)
                    return;
            }
        }
        bool ignored = false;
        for (const CGcFileItem& f : files)
            ignored |= f.Status == '!';
        CGcJob job;
        job.OpId = id == CM_MARKRESOLVED ? IDS_OP_RESOLVE : IDS_OP_STAGE;
        job.Op = id == CM_MARKRESOLVED ? "resolve" : "stage";
        std::vector<std::wstring> a = {L"add"};
        if (ignored)
            a.push_back(L"-f");
        job.Steps.push_back(GcPathStep(a, GcPathsOf(files)));
        GcRunJob(this, job);
        return;
    }
    case CM_UNSTAGE:
    {
        std::vector<CGcFileItem> files = StagedList.Selected();
        if (files.empty() || busy)
            return;
        CGcJob job;
        job.OpId = IDS_OP_UNSTAGE;
        job.Op = "unstage";
        if (repo->HeadOid.empty())
            job.Steps.push_back(GcPathStep({L"rm", L"--cached", L"-r", L"--quiet"}, GcPathsOf(files, true)));
        else
            job.Steps.push_back(GcPathStep({L"restore", L"--staged"}, GcPathsOf(files, true)));
        GcRunJob(this, job);
        return;
    }
    case CM_STAGEALL:
    {
        CGcJob job;
        job.OpId = IDS_OP_STAGE;
        job.Op = "stage";
        CGcJobStep s;
        s.Args = {L"add", L"-A"};
        job.Steps.push_back(s);
        GcRunJob(this, job);
        return;
    }
    case CM_UNSTAGEALL:
    {
        CGcJob job;
        job.OpId = IDS_OP_UNSTAGE;
        job.Op = "unstage";
        CGcJobStep s;
        if (repo->HeadOid.empty())
            s.Args = {L"rm", L"--cached", L"-r", L"--quiet", L"--", L"."};
        else
            s.Args = {L"reset", L"-q"};
        job.Steps.push_back(s);
        GcRunJob(this, job);
        return;
    }
    case CM_DISCARD:
    {
        if (busy)
            return;
        bool fromStaged = repo->View == 0 && FilesFocus == &StagedList;
        std::vector<CGcFileItem> files = fromStaged ? StagedList.Selected() : UnstagedList.Selected();
        if (files.empty())
        {
            // the toolbar's Discard without a selection: all unstaged changes of tracked files
            if (repo->View != 0)
                SetView(0);
            for (const CGcFileItem& f : UnstagedList.Files)
                if (f.Status != '?' && f.Status != '!' && !f.Conflict)
                    files.push_back(f);
            fromStaged = false;
        }
        if (files.empty())
            return;
        std::vector<CGcFileItem> tracked, untracked;
        for (const CGcFileItem& f : files)
        {
            if (f.Conflict)
                continue;
            if (f.Status == '?' || f.Status == '!' || (fromStaged && f.Status == 'A'))
                untracked.push_back(f);
            else
                tracked.push_back(f);
        }
        if (tracked.empty() && untracked.empty())
            return;
        std::wstring text;
        if (!tracked.empty())
            text = GcFormatStr(IDS_Q_DISCARD, (int)tracked.size(), GcNameList(tracked).c_str());
        if (!untracked.empty())
            text += (text.empty() ? L"" : L"\n") + GcFormatStr(IDS_Q_DISCARDUNTRACKED, (int)untracked.size(), GcNameList(untracked).c_str());
        if (!GcAsk(this, text, IDS_BTN_DISCARD, 2))
            return;
        std::vector<std::wstring> recycle;
        for (const CGcFileItem& f : untracked)
            recycle.push_back(AbsPath(f.Path));
        std::vector<std::string> addedInIndex;
        for (const CGcFileItem& f : untracked)
            if (f.Status == 'A')
                addedInIndex.push_back(f.Path);
        CGcJob job;
        job.OpId = IDS_OP_DISCARD;
        job.Op = "discard";
        job.Summary = std::to_string(files.size()) + " files";
        job.SnapshotPaths = GcPathsOf(tracked);
        if (!tracked.empty())
        {
            if (fromStaged)
            {
                std::vector<std::string> inHead;
                for (const CGcFileItem& f : tracked)
                {
                    inHead.push_back(f.Path);
                    if (!f.OrigPath.empty())
                        inHead.push_back(f.OrigPath);
                }
                job.Steps.push_back(GcPathStep({L"restore", L"--source=HEAD", L"--staged", L"--worktree"}, inHead));
            }
            else
                job.Steps.push_back(GcPathStep({L"restore", L"--worktree"}, GcPathsOf(tracked)));
        }
        if (!addedInIndex.empty())
            job.Steps.push_back(GcPathStep({L"rm", L"--cached", L"-r", L"--quiet"}, addedInIndex));
        if (job.Steps.empty())
            job.Op.clear(); // only untracked files: the Recycle Bin is their undo
        job.After = [this, recycle](const CGcResult& r)
        {
            if (!r.Ok() && r.Started)
                return false;
            std::wstring err;
            if (!GcRecycle(recycle, &err))
            {
                std::wstring list;
                for (size_t i = 0; i < recycle.size() && i < 10; i++)
                    list += recycle[i] + L"\n";
                if (GcAsk(this, GcFormatStr(IDS_Q_PERMANENT, list.c_str()), IDS_BTN_PERMANENT, 2))
                    for (const std::wstring& p : recycle)
                        GcDeleteTree(p);
            }
            return false;
        };
        if (job.Steps.empty())
        {
            // nothing for Git: a job without steps still refreshes
            CGcJobStep noop;
            noop.Args = {L"--version"};
            job.Steps.push_back(noop);
        }
        GcRunJob(this, job);
        return;
    }
    case CM_REMOVE:
    {
        std::vector<CGcFileItem> files;
        for (const CGcFileItem& f : UnstagedList.Selected())
            if (f.Status != '?' && f.Status != '!')
                files.push_back(f);
        if (files.empty())
        {
            OnCommand(CM_DISCARD, NULL, 0); // untracked: Remove = to the Recycle Bin
            return;
        }
        if (!GcAsk(this, GcFormatStr(IDS_Q_REMOVE, (int)files.size(), GcNameList(files).c_str()), IDS_BTN_REMOVE, 2))
            return;
        CGcJob job;
        job.OpId = IDS_OP_REMOVE;
        job.Op = "remove";
        job.SnapshotPaths = GcPathsOf(files);
        job.Steps.push_back(GcPathStep({L"rm", L"-r", L"-f", L"--quiet"}, GcPathsOf(files)));
        GcRunJob(this, job);
        return;
    }
    case CM_STOPTRACKING:
    {
        std::vector<CGcFileItem> files;
        for (const CGcFileItem& f : UnstagedList.Selected())
            if (f.Status != '?' && f.Status != '!')
                files.push_back(f);
        if (files.empty())
            return;
        if (!GcAsk(this, GcFormatStr(IDS_Q_STOPTRACKING, (int)files.size()), IDS_BTN_RUN))
            return;
        CGcJob job;
        job.OpId = IDS_OP_REMOVE;
        job.Op = "stop-tracking";
        job.Steps.push_back(GcPathStep({L"rm", L"--cached", L"-r", L"--quiet"}, GcPathsOf(files)));
        GcRunJob(this, job);
        return;
    }
    case CM_IGNORE:
    {
        std::vector<CGcFileItem> files = UnstagedList.Selected();
        if (files.empty())
            return;
        CGcIgnoreReq r;
        if (!GcIgnoreDialog(this, files, &r))
            return;
        std::wstring file = r.Exclude ? (repo->Paths.CommonDir.empty() ? repo->Paths.GitDir : repo->Paths.CommonDir) + L"\\info\\exclude"
                                      : repo->Paths.TopLevel + L"\\.gitignore";
        if (r.Exclude)
            CreateDirectoryW(((repo->Paths.CommonDir.empty() ? repo->Paths.GitDir : repo->Paths.CommonDir) + L"\\info").c_str(), NULL);
        if (!GcAppendLine(file, r.Pattern))
        {
            ShowError(IDS_OP_IGNORE, GcFormatStr(IDS_E_WRITEFAILED, file.c_str()));
            return;
        }
        bool trackedSel = false;
        for (const CGcFileItem& f : files)
            trackedSel |= f.Status != '?' && f.Status != '!';
        if (trackedSel)
            OnCommand(CM_STOPTRACKING, NULL, 0);
        else
            Refresh(repo, false);
        return;
    }
    case CM_SHOWDIFF:
    {
        int kind;
        std::vector<CGcFileItem> files = CurrentFiles(&kind);
        if (files.empty())
            return;
        std::string a = kind == 0 ? Changed.ContextA : std::string(), b = kind == 0 ? Changed.ContextB : std::string();
        ShowDiff(files.front(), kind, a, b);
        return;
    }
    case CM_VIEWFILE:
    case CM_EDITFILE:
    {
        int kind;
        std::vector<CGcFileItem> files = CurrentFiles(&kind);
        if (files.empty())
            return;
        const CGcFileItem& f = files.front();
        bool atCommit = kind == 0 && !Changed.ContextB.empty();
        if (!atCommit || id == CM_EDITFILE)
        {
            std::wstring p = AbsPath(f.Path);
            BOOL ok = id == CM_VIEWFILE ? SalamanderGeneral->ViewFileW(p.c_str()) : SalamanderGeneral->EditFileW(p.c_str());
            if (!ok)
                ShowInfo(GcFormatStr(IDS_E_NOFILE, p.c_str()));
            return;
        }
        // the file as it is in the commit (a deleted file: as it was in the parent)
        std::string rev = Changed.ContextB;
        if (f.Status == 'D')
            rev += "^";
        CGcRepoCtx ctx = repo->Ctx();
        std::string path = f.Path;
        std::wstring tag = GcW(Changed.ContextB.substr(0, 10));
        auto out = std::make_shared<std::wstring>();
        GcAsync(
            HWindow, [ctx, rev, path, tag, out]()
            { *out = GcExtractTemp(ctx, rev, path, tag); },
            [this, out, path]()
            {
                if (out->empty() || !SalamanderGeneral->ViewFileW(out->c_str()))
                    ShowInfo(GcFormatStr(IDS_E_NOFILE, GcW(path).c_str()));
            });
        return;
    }
    case CM_COPYPATH:
    case CM_COPYFILES:
    {
        int kind;
        std::wstring t;
        for (const CGcFileItem& f : CurrentFiles(&kind))
            t += (id == CM_COPYPATH ? AbsPath(f.Path) : GcW(f.Path)) + L"\r\n";
        if (t.size() >= 2)
            t.resize(t.size() - 2);
        if (!t.empty())
            GcCopyText(HWindow, t);
        return;
    }

    // --- Actions: an operation in progress ---
    case CM_CONTINUE:
    {
        int conflicts = 0;
        for (const CSalGitStatusEntry& e : repo->Status.Entries)
            if (e.Kind == sgskUnmerged)
                conflicts++;
        if (conflicts > 0)
        {
            ShowInfo(GcFormatStr(IDS_E_CONFLICTSREMAIN, conflicts));
            SetView(0);
            return;
        }
        CGcJob job;
        job.OpId = IDS_OP_CONTINUE;
        job.RefreshHistory = true;
        CGcJobStep s;
        s.Env.push_back({L"GIT_EDITOR", L"true"});
        if (repo->State.Rebase)
            s.Args = {L"rebase", L"--continue"};
        else if (repo->State.CherryPick)
            s.Args = {L"cherry-pick", L"--continue"};
        else if (repo->State.Revert)
            s.Args = {L"revert", L"--continue"};
        else if (repo->State.Merge)
        {
            std::wstring text = GcEditText(CommitEdit);
            if (text.find_first_not_of(L" \t\r\n") == std::wstring::npos)
                s.Args = {L"commit", L"--no-edit"};
            else
            {
                s.Args = {L"commit", L"-F", L"-"};
                s.HasStdin = true;
                s.Stdin = GcMessageU8(text);
            }
            job.Op = "commit";
        }
        else
            return;
        job.Steps.push_back(s);
        int tid = repo->Id;
        auto after = GcConflictsAreState(this);
        job.After = [this, tid, after](const CGcResult& r)
        {
            if (r.Ok())
            {
                CGcTabRepo* t = TabById(tid);
                if (t != nullptr && t == Repo())
                    SetWindowTextW(CommitEdit, L"");
                return false;
            }
            return after(r);
        };
        GcRunJob(this, job);
        return;
    }
    case CM_ABORT:
    case CM_SKIP:
    {
        const WCHAR* what = repo->State.Rebase ? L"rebase" : repo->State.CherryPick ? L"cherry-pick"
                                                         : repo->State.Revert       ? L"revert"
                                                                                    : L"merge";
        if (id == CM_ABORT && !GcAsk(this, GcStr(IDS_Q_ABORT), IDS_B_ABORT, 2))
            return;
        CGcJob job;
        job.OpId = id == CM_ABORT ? IDS_OP_ABORT : IDS_OP_CONTINUE;
        job.RefreshHistory = true;
        CGcJobStep s;
        s.Args = {what, id == CM_ABORT ? L"--abort" : L"--skip"};
        s.Env.push_back({L"GIT_EDITOR", L"true"});
        job.Steps.push_back(s);
        job.After = GcConflictsAreState(this);
        GcRunJob(this, job);
        return;
    }
    case CM_USEMINE:
    case CM_USETHEIRS:
    {
        std::vector<CGcFileItem> files;
        for (const CGcFileItem& f : UnstagedList.Selected())
            if (f.Conflict)
                files.push_back(f);
        if (files.empty())
            return;
        bool mine = id == CM_USEMINE;
        if (!GcAsk(this, GcFormatStr(mine ? IDS_Q_USEMINE : IDS_Q_USETHEIRS, (int)files.size()), IDS_BTN_RUN, 2))
            return;
        // during a rebase "ours" is the branch being rebased onto: mine = theirs
        bool ours = repo->State.Rebase ? !mine : mine;
        CGcJob job;
        job.OpId = IDS_OP_RESOLVE;
        job.Op = "resolve";
        job.SnapshotPaths = GcPathsOf(files);
        job.Steps.push_back(GcPathStep({L"checkout", ours ? L"--ours" : L"--theirs"}, GcPathsOf(files)));
        job.Steps.push_back(GcPathStep({L"add"}, GcPathsOf(files)));
        GcRunJob(this, job);
        return;
    }
    case CM_MARKUNRESOLVED:
    {
        std::vector<CGcFileItem> files = StagedList.Selected();
        if (files.empty())
            return;
        CGcJob job;
        job.OpId = IDS_OP_RESOLVE;
        job.SnapshotPaths = GcPathsOf(files);
        job.Op = "resolve";
        job.Steps.push_back(GcPathStep({L"checkout", L"-m"}, GcPathsOf(files)));
        GcRunJob(this, job);
        return;
    }
    case CM_MERGETOOL:
    {
        std::vector<CGcFileItem> files;
        for (const CGcFileItem& f : UnstagedList.Selected())
            if (f.Conflict)
                files.push_back(f);
        if (files.empty())
            return;
        if (repo->Untrusted)
        {
            ShowInfo(GcStr(IDS_B_UNTRUSTED));
            return;
        }
        CGcJob job;
        job.OpId = IDS_OP_RESOLVE;
        CGcJobStep s;
        s.Args = {L"mergetool", L"--no-prompt", L"--"};
        for (const CGcFileItem& f : files)
            s.Args.push_back(GcW(f.Path));
        job.Steps.push_back(s);
        job.After = [this](const CGcResult& r)
        {
            if (!r.Ok() && (r.Err.find("merge.tool") != std::string::npos || r.Out.find("merge.tool") != std::string::npos))
            {
                ShowInfo(GcStr(IDS_E_NOMERGETOOL));
                return true;
            }
            return false;
        };
        GcRunJob(this, job);
        return;
    }
    case CM_RESOLVE_FC:
    {
        std::vector<CGcFileItem> files;
        for (const CGcFileItem& f : UnstagedList.Selected())
            if (f.Conflict)
                files.push_back(f);
        if (files.empty())
            return;
        CGcRepoCtx ctx = repo->Ctx();
        std::string path = files.front().Path;
        auto out = std::make_shared<std::pair<std::wstring, std::wstring>>();
        GcAsync(
            HWindow,
            [ctx, path, out]()
            {
                out->first = GcExtractTemp(ctx, ":2", path, L"ours");
                out->second = GcExtractTemp(ctx, ":3", path, L"theirs");
            },
            [this, out, path]()
            {
                std::wstring work = AbsPath(path);
                // mine (the working file with the conflict markers) against theirs
                const std::wstring& other = !out->second.empty() ? out->second : out->first;
                if (other.empty() || !SalamanderGeneral->CompareFilesW(work.c_str(), other.c_str()))
                    ShowInfo(GcFormatStr(IDS_E_NOFILE, GcW(path).c_str()));
            });
        return;
    }

    // --- Git LFS ---
    case CM_LFS_TRACK:
    case CM_LFS_UNTRACK:
    {
        std::string pattern;
        if (!GcLfsPatternDialog(this, id == CM_LFS_UNTRACK, &pattern))
            return;
        GcSimpleJob(this, IDS_OP_LFS, {L"lfs", id == CM_LFS_TRACK ? L"track" : L"untrack", GcW(pattern)});
        return;
    }
    case CM_LFS_FETCH:
        GcSimpleJob(this, IDS_OP_LFS, {L"lfs", L"fetch"}, gccNetwork);
        return;
    case CM_LFS_PULL:
        GcSimpleJob(this, IDS_OP_LFS, {L"lfs", L"pull"}, gccNetwork);
        return;
    case CM_LFS_CHECKOUT:
        GcSimpleJob(this, IDS_OP_LFS, {L"lfs", L"checkout"});
        return;
    case CM_LFS_PRUNE:
        if (GcAsk(this, GcStr(IDS_Q_LFSPRUNE), IDS_BTN_DELETE, 2))
            GcSimpleJob(this, IDS_OP_LFS, {L"lfs", L"prune"}, gccNetwork);
        return;
    case CM_LFS_INSTALLREPO:
    {
        std::wstring cfgFile = (repo->Paths.CommonDir.empty() ? repo->Paths.GitDir : repo->Paths.CommonDir) + L"\\config";
        if (GcAsk(this, GcFormatStr(IDS_Q_LFSINSTALLREPO, cfgFile.c_str()), IDS_BTN_ENABLE))
            GcSimpleJob(this, IDS_OP_LFS, {L"lfs", L"install", L"--local"});
        return;
    }
    case CM_LFS_INSTALLUSER:
    {
        WCHAR home[MAX_PATH] = L"%USERPROFILE%";
        ExpandEnvironmentStringsW(L"%USERPROFILE%\\.gitconfig", home, _countof(home));
        if (GcAsk(this, GcFormatStr(IDS_Q_LFSINSTALLUSER, home), IDS_BTN_ENABLE))
            GcSimpleJob(this, IDS_OP_LFS, {L"lfs", L"install"});
        return;
    }
    }
}
