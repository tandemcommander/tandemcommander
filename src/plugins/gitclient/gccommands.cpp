// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gccommands.cpp - the commands of the Git window (gccmds.h): the menu bar, the toolbar, the
// context menus, the bands and the window's keys all end in CGcFrame::OnCommand. Write and
// network operations run through GcRunJob (gcops.h): journaled, with safety snapshots of what
// they throw away, never two at a time in one repository.

#include "precomp.h"
#include "gcsignin.h"
#include "gcframe.h"
#include "gccmds.h"
#include "gcops.h"
#include "gcdialogs.h"
#include "gcdiffwnd.h"
#include "gcform.h"
#include "gcicons.h"

static std::function<bool(const CGcResult&)> GcConflictsAreState(CGcFrame* f);
static void GcSaveRepoSettings(CGcTabRepo* repo);
static const CSalGitLogRecord* GcCommitOf(CGcTabRepo* repo, const std::string& oid);
static std::function<bool(const CGcResult&)> GcPushAfter(CGcFrame* f, int id, CGcPushReq r);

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
        s += L"    " + (files[i].OrigPath.empty() ? std::wstring() : GcW(files[i].OrigPath) + L" \x2192 ") + GcW(files[i].Path) + L"\n";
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
    CreateDirectoryW(GcExact(dir).c_str(), NULL);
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
    // 455 H3: a folder of its own per request - two copies of one file (two revisions, two
    // windows) never take each other's place while a viewer has the first open
    static std::atomic<unsigned long> counter{0};
    dir += L"\\" + SalGitTempFolderName(GcW(SalGitTempLeafName(GcU8(tag))), GetCurrentProcessId(), ++counter);
    CreateDirectoryW(GcExact(dir).c_str(), NULL);
    // the last component only, made a safe Windows name: a name from a commit ("..\\x") never
    // leaves the folder (review:449)
    std::wstring leaf = GcW(SalGitTempLeafName(path));
    std::wstring file = dir + L"\\" + (leaf.empty() ? std::wstring(L"file") : leaf);
    SetFileAttributesW(GcExact(file).c_str(), FILE_ATTRIBUTE_NORMAL); // the copy of an earlier View is read-only
    HANDLE h = CreateFileW(GcExact(file).c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return std::wstring();
    DWORD w = 0;
    BOOL ok = WriteFile(h, data.data(), (DWORD)data.size(), &w, NULL) && w == data.size();
    CloseHandle(h);
    if (!ok)
        return std::wstring();
    SetFileAttributesW(GcExact(file).c_str(), FILE_ATTRIBUTE_READONLY);
    return file;
}

static std::wstring GcPathList(const std::vector<std::wstring>& paths)
{
    std::wstring s;
    for (size_t i = 0; i < paths.size() && i < 10; i++)
        s += paths[i] + L"\n";
    if (paths.size() > 10)
        s += L"...\n";
    return s;
}

// moves files to the Recycle Bin; 'error' = why not. The names are ones Windows reads as they are (545: the
// caller keeps the others - the shell would take another file)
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
    // every volume must have a Recycle Bin: otherwise the shell deletes for good and says nothing
    std::set<std::wstring> volumes;
    for (const std::wstring& f : files)
    {
        if (SalPathWin32AltersW(f.c_str())) // 545: never for the shell
        {
            if (error != nullptr)
                *error = f;
            return false;
        }
        WCHAR vol[MAX_PATH + 1];
        // plain path: names Windows reads as another one were refused above
        if (!GetVolumePathNameW(f.c_str(), vol, _countof(vol)))
        {
            if (error != nullptr)
                *error = f;
            return false;
        }
        volumes.insert(vol);
    }
    for (const std::wstring& v : volumes)
    {
        SHQUERYRBINFO info = {sizeof(info)};
        // plain path: the root of a volume, its files were checked above
        if (FAILED(SHQueryRecycleBinW(v.c_str(), &info)) || GetDriveTypeW(v.c_str()) == DRIVE_REMOTE)
        {
            if (error != nullptr)
                *error = v;
            return false;
        }
    }
    SHFILEOPSTRUCTW op = {};
    op.wFunc = FO_DELETE;
    op.pFrom = list.c_str();
    op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_WANTNUKEWARNING | FOF_SILENT | FOF_NOERRORUI;
    int r;
    {
        CGcModalScope modal; // the shell may pump messages: a close waits for its end (rule 143)
        // plain path: names Windows reads as another one were refused above
        r = SHFileOperationW(&op);
    }
    if (r != 0 || op.fAnyOperationsAborted)
    {
        if (error != nullptr)
            *error = GcFormat(L"0x%X", r);
        return false;
    }
    return true;
}

static bool GcPathExists(const std::wstring& path)
{
    if (GetFileAttributesW(GcExact(path).c_str()) != INVALID_FILE_ATTRIBUTES)
        return true;
    DWORD e = GetLastError(); // (an item that may not be read is there)
    return e != ERROR_FILE_NOT_FOUND && e != ERROR_PATH_NOT_FOUND;
}

// deletes exactly 'path' (a file, a folder with all inside, a link - never what it leads to) for good; 0 = done,
// else the system's error of the first item that stays, 'at' = that item. A walk, not a recursion (528)
static DWORD GcDeleteTree(const std::wstring& path, std::wstring* at)
{
    struct CItem
    {
        std::wstring Path;
        HANDLE Folder; // open while its content is deleted: nobody can put a link in its place
    };
    std::vector<CItem> todo = {{path, NULL}};
    DWORD first = 0;
    auto fail = [&first, at](const std::wstring& p, DWORD err)
    {
        if (first == 0)
        {
            first = err != 0 ? err : ERROR_ACCESS_DENIED;
            *at = p;
        }
    };
    while (!todo.empty())
    {
        const std::wstring p = todo.back().Path;
        const std::wstring exact = GcExact(p);
        const bool listed = todo.back().Folder != NULL;
        if (listed) // its content was gone through
            CloseHandle(todo.back().Folder);
        DWORD a = GetFileAttributesW(exact.c_str());
        if (a == INVALID_FILE_ATTRIBUTES)
        {
            fail(p, GetLastError());
            todo.pop_back();
            continue;
        }
        const bool folder = (a & FILE_ATTRIBUTE_DIRECTORY) != 0 && (a & FILE_ATTRIBUTE_REPARSE_POINT) == 0;
        if (folder && !listed)
        {
            HANDLE d = CreateFileW(exact.c_str(), FILE_READ_ATTRIBUTES | FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                                   OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
            BY_HANDLE_FILE_INFORMATION bi;
            if (d == INVALID_HANDLE_VALUE || !GetFileInformationByHandle(d, &bi) || (bi.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0)
            {
                fail(p, d == INVALID_HANDLE_VALUE ? GetLastError() : ERROR_ACCESS_DENIED);
                if (d != INVALID_HANDLE_VALUE)
                    CloseHandle(d);
                todo.pop_back();
                continue;
            }
            todo.back().Folder = d;
            WIN32_FIND_DATAW fd;
            HANDLE h = FindFirstFileW(GcExact(p + L"\\*").c_str(), &fd);
            if (h == INVALID_HANDLE_VALUE)
            {
                fail(p, GetLastError());
                CloseHandle(d);
                todo.pop_back();
                continue;
            }
            do
            {
                if (wcscmp(fd.cFileName, L".") != 0 && wcscmp(fd.cFileName, L"..") != 0)
                    todo.push_back({p + L"\\" + fd.cFileName, NULL});
            } while (FindNextFileW(h, &fd));
            FindClose(h);
            continue;
        }
        todo.pop_back();
        const bool readOnly = (a & FILE_ATTRIBUTE_READONLY) != 0;
        if (readOnly)
            SetFileAttributesW(exact.c_str(), a & ~FILE_ATTRIBUTE_READONLY);
        if (!((a & FILE_ATTRIBUTE_DIRECTORY) != 0 ? RemoveDirectoryW(exact.c_str()) : DeleteFileW(exact.c_str())))
        {
            DWORD err = GetLastError();
            if (readOnly)
                SetFileAttributesW(exact.c_str(), a); // it stays as it was
            fail(p, err);
        }
    }
    return first;
}

// appends a line to a text file (.gitignore, info/exclude), keeping its bytes
static bool GcAppendLine(const std::wstring& file, const std::string& line)
{
    std::string data;
    HANDLE h = CreateFileW(GcExact(file).c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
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
    return GcWriteFileExact(file, data).empty();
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
    if (CommitAmend && !repo->HeadOid.empty())
    {
        int tid = repo->Id;
        std::string on = GcRemoteContaining(repo->Ctx(), repo->HeadOid, true); // 455 P7
        if (TabById(tid) != repo)
            return;
        if (!on.empty() && Box(GcFormatStr(IDS_Q_AMENDPUSHED, GcW(on).c_str()), MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES)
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
    {
        c.Args.push_back(L"--no-edit");
        if (inOp && !CommitAmend)
            c.Args.push_back(L"--cleanup=strip"); // 455 G5: MERGE_MSG's "# Conflicts:" lines are not committed
    }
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
    // 455 G1: a queue of picks or reverts (several commits, one stopped): after its commit the
    // rest of the queue is applied, as `git cherry-pick --continue` does
    if (repo->State.Sequencer != 0 && !CommitAmend)
    {
        CGcJobStep q;
        q.Args = {repo->State.Sequencer == 'r' ? L"revert" : L"cherry-pick", L"--continue"};
        q.Env.push_back({L"GIT_EDITOR", L"true"});
        job.Steps.push_back(q);
    }
    bool push = CommitPush && !repo->Upstream.empty();
    int id = repo->Id;
    std::wstring committed = blank ? std::wstring() : text;
    job.After = [this, id, push, committed](const CGcResult& r)
    {
        CGcTabRepo* repo = TabById(id);
        if (repo == nullptr || !r.Ok())
            return false;
        GcRememberMessage(repo, committed);
        if (repo == Repo())
        {
            SetCommitText(L"");
            CommitAmend = false;
            UpdateCommitBar();
        }
        repo->DraftMessage.clear();
        repo->Amend = false;
        GcSaveDraft(repo);
        if (push)
        {
            CGcJob pj;
            pj.TabId = id; // 455 T1: the commit's tab, whichever is active when the commit ends
            pj.OpId = IDS_OP_PUSH;
            pj.Class = gccNetwork;
            pj.RefreshHistory = true;
            CGcJobStep s;
            s.Args = {L"push", L"--progress"};
            pj.Steps.push_back(s);
            CGcPushReq pr;
            pr.Branch = repo->HeadBranch;
            // where Git pushes (pushRemote / pushDefault / push.default - review 451 rounds 5-6);
            // no remote: no rejection question, no force push to a guessed one
            SalGitPushDest(repo->HeadBranch, repo->Push, repo->PushRemote, &pr.Remote, &pr.RemoteBranch);
            pj.After = GcPushAfter(this, id, pr);
            // after this job ends: the commit job refreshes, then the push starts
            GcPostAsync(HWindow, [this, pj]()
                        { GcRunJob(this, pj); });
        }
        return false;
    };
    GcRunJob(this, job);
}

// ---------------------------------------------------------------------------
// helpers of the commands

// asks before a write: a form with a warning / question icon and the action's own button
static bool GcAsk(CGcFrame* f, const std::wstring& text, int buttonText, int icon = 3, bool safeDefault = false)
{
    return GcAskAction(f->HWindow, text, GcStr(buttonText), icon, safeDefault);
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

// rewriting commits that are already on a remote (rebase, reset) warns with them and goes on only
// when confirmed (Q047); 'base' = what stays (the commits of HEAD not in 'base' are rewritten)
static bool GcPushedRewriteOk(CGcFrame* f, CGcTabRepo* repo, const std::string& base, int buttonId)
{
    CGcRepoCtx ctx = repo->Ctx();
    auto list = [&](bool notRemotes)
    {
        std::vector<std::wstring> a = {L"rev-list", L"--max-count=500"};
        if (notRemotes)
            a.insert(a.end(), {L"--not", L"--remotes", L"--not"});
        a.insert(a.end(), {L"--end-of-options", L"HEAD", L"^" + GcW(base)});
        CGcResult res = GcRunPumped(ctx.Make(a)); // 455 P7
        std::set<std::string> oids;
        std::vector<std::string> order;
        for (const std::string& l : SalGitLines(res.Out))
            if (!l.empty() && oids.insert(l).second)
                order.push_back(l);
        return std::make_pair(order, oids);
    };
    auto all = list(false);
    auto local = list(true);
    std::wstring text;
    int n = 0;
    for (const std::string& oid : all.first)
    {
        if (local.second.count(oid) != 0)
            continue;
        if (++n > 10)
        {
            text += L"  ...\n";
            break;
        }
        const CSalGitLogRecord* c = GcCommitOf(repo, oid);
        text += L"  " + GcW(oid.substr(0, 7)) + (c != nullptr ? L"  " + GcW(c->Subject) : std::wstring()) + L"\n";
    }
    if (n == 0)
        return true;
    return GcAsk(f, GcStr(IDS_Q_PUSHEDREWRITE) + L"\n\n" + text, buttonId, 2, true);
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
    // 451: "Updating files: 45%" also without a terminal
    if (!args.empty() && args[0] == L"switch" && std::find(args.begin(), args.end(), L"--progress") == args.end())
        args.insert(args.begin() + 1, L"--progress");
    if (!retried && repo->HeadBranch.empty() && !repo->HeadOid.empty())
    {
        // leaving a detached HEAD: its commits on no branch, tag or remote are lost from sight
        CGcRepoCtx ctx = repo->Ctx();
        CGcResult r = GcRunPumped(ctx.Make({L"rev-list", L"--count", L"HEAD", L"--not", L"--branches", L"--tags", L"--remotes"})); // 455 P7
        int n = r.Ok() ? atoi(SalGitTrimEol(r.Out).c_str()) : 0;
        if (n > 0)
        {
            CGcForm form;
            form.Title = GcStr(IDS_PLUGINNAME);
            form.IconKind = 2;
            form.WidthDip = 460;
            form.AddText(GcFormatStr(IDS_Q_DETACHEDLEAVE, n));
            form.AddButton(IDOK, GcStr(IDS_BTN_RUN));
            form.AddButton(100, GcStr(IDS_B_CREATEBRANCH));
            form.AddButton(IDCANCEL, GcStr(IDS_BTN_CANCEL));
            int b;
            {
                CGcModalScope modal;
                b = form.Show(f->HWindow);
            }
            if (b == 100)
                f->OnCommand(CM_B_CREATEBRANCH, NULL, 0);
            if (b != IDOK)
                return;
        }
    }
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
        if (r.Err.find("would be overwritten") == std::string::npos || f->TabById(id) == nullptr)
            return false;
        // 455 T1 (review round 2): the question waits until no other question is open, then shows
        // its own tab
        f->WhenNoModal([f, id, args]()
                       {
        if (f->ActivateTabById(id, true) == nullptr)
            return;
        if (!GcAsk(f, GcFormatStr(IDS_Q_STASHFIRST, GcStr(IDS_OP_CHECKOUT).c_str()), IDS_BTN_STASHRUN))
            return;
        if (f->TabById(id) == nullptr)
            return;
        CGcJob j2;
        j2.TabId = id;
        j2.OpId = IDS_OP_CHECKOUT;
        j2.Op = "checkout";
        j2.RefreshHistory = true;
        j2.StashToken = GcNewStashToken();
        CGcJobStep st = GcStashPushStep("checkout", j2.StashToken);
        st.Args.insert(st.Args.begin() + 2, L"--include-untracked");
        j2.Steps.push_back(st);
        CGcJobStep co;
        co.Args = args;
        j2.Steps.push_back(co);
        j2.Steps.push_back(GcStashPopStep(j2.StashToken));
        GcPostAsync(f->HWindow, [f, j2]()
                    {
                        CGcFollowUp fu(j2.TabId); // 461: the answer's operation keeps its result
                        GcRunJob(f, j2); }); });
        return true;
    };
    GcRunJob(f, job);
}

// local changes before a merge or a rebase: put aside by Git (--autostash, kept through a
// conflict until the operation ends or is aborted) after a question; FALSE = cancelled
static bool GcAutostashAsked(CGcFrame* f, CGcTabRepo* repo, int opId, bool* autostash)
{
    *autostash = false;
    CGcResult st = GcRunPumped(repo->Ctx().Make({L"status", L"--porcelain", L"--untracked-files=no", L"--ignore-submodules"})); // 455 P7
    if (!st.Ok() || SalGitTrimEol(st.Out).empty())
        return true;
    if (!GcAsk(f, GcFormatStr(IDS_Q_STASHFIRST, GcStr(opId).c_str()), IDS_BTN_STASHRUN))
        return false;
    *autostash = true;
    return true;
}

static void GcSimpleJob(CGcFrame* f, int opId, std::vector<std::wstring> args, CGcClass cls = gccWrite, const std::string& op = std::string(),
                        bool history = false, int nameId = 0)
{
    CGcJob job;
    job.OpId = opId;
    if (nameId != 0) // 451 (S18): the menu's name where IDS_OP_* is generic ("Fetch LFS Content")
    {
        job.Name = GcNoMnemonic(GcStr(nameId));
        while (!job.Name.empty() && job.Name.back() == L'.')
            job.Name.pop_back();
    }
    job.Op = op;
    job.Class = cls;
    job.RefreshHistory = history;
    CGcJobStep s;
    s.Args = args;
    job.Steps.push_back(s);
    GcRunJob(f, job);
}

// posts 'fn' to run on the window's thread after the current message (a follow-up job after a job's
// end: the ending job's refresh comes first)
static void GcPostLater(CGcFrame* f, std::function<void()> fn)
{
    GcPostAsync(f->HWindow, std::move(fn));
}

// the pull mode this repository uses (Q049): Git's configuration, else the remembered answer, else
// sgpmUnset (a fast-forward runs; diverged branches ask)
static int GcEffectivePullMode(CGcTabRepo* repo)
{
    if (repo->PullConfig != sgpmUnset)
        return repo->PullConfig;
    switch (repo->Settings.PullMode)
    {
    case 1:
        return sgpmRebase;
    case 2:
        return sgpmFastForwardOnly;
    case 3:
        return sgpmMerge;
    }
    return sgpmUnset;
}

static bool GcRunPull(CGcFrame* f, CGcTabRepo* repo, const CGcPullReq& r, const std::string& stashed);

// a pull whose branches diverged with nothing configured: Merge / Rebase / Cancel, the answer
// remembered for the repository (nothing written to the Git configuration); then the pull again;
// asked for its own tab (455 T1)
static void GcPullDivergedAsk(CGcFrame* f, int id, CGcPullReq r, std::string stashed, std::wstring top)
{
    CGcTabRepo* repo = f->ActivateTabById(id, true); // 455 T1: the question shows its own tab
    if (repo == nullptr)
    {
        // the tab was closed while the question waited: the changes put aside before the pull stay
        // in the stash - said, never silent (review round 4, Inbox item of 455)
        if (!stashed.empty() && !f->ClosingAll)
            f->Box(top + L"\n\n" + GcStr(IDS_E_STASHKEPT), MB_OK | MB_ICONEXCLAMATION);
        return;
    }
    CGcForm form;
    form.Title = GcStr(IDS_G_PULL_TITLE);
    form.IconKind = 2;
    form.WidthDip = 460;
    form.AddText(GcStr(IDS_Q_PULLMODE));
    form.AddButton(IDOK, GcStr(IDS_BTN_MERGE));
    form.AddButton(100, GcStr(IDS_BTN_REBASE));
    form.AddButton(IDCANCEL, GcStr(IDS_BTN_CANCEL));
    int b;
    {
        CGcModalScope modal;
        b = form.Show(f->HWindow);
    }
    if (b != IDOK && b != 100)
    {
        if (!stashed.empty()) // the changes put aside before the pull come back
            GcPostLater(f, [f, id, stashed, top]()
                        { f->WhenNoModal([f, id, stashed, top]()
                                         {
                CGcTabRepo* rp = f->TabById(id);
                bool started = false;
                if (rp != nullptr)
                {
                    CGcJob job;
                    job.TabId = id; // 455 T1
                    job.OpId = IDS_OP_PULL;
                    job.StashToken = stashed;
                    job.Steps.push_back(GcStashPopStep(stashed));
                    CGcFollowUp fu(id); // 461: the answer's operation keeps its result
                    started = GcRunJob(f, job);
                }
                // review round 4 (A-F1): refused (the tab busy meanwhile) or gone - said, never silent
                if (!started && !f->ClosingAll)
                    f->Box(top + L"\n\n" + GcStr(IDS_E_STASHKEPT), MB_OK | MB_ICONEXCLAMATION); }); });
        return;
    }
    repo = f->TabById(id);
    if (repo == nullptr)
        return;
    repo->Settings.PullMode = b == 100 ? 1 : 3;
    GcSaveRepoSettings(repo);
    CGcPullReq again = r;
    again.Mode = b == 100 ? sgpmRebase : sgpmMerge;
    again.Stash = false; // already put aside: the pull's job pops it
    GcPostLater(f, [f, id, again, stashed, top]()
                { f->WhenNoModal([f, id, again, stashed, top]()
                                 {
        CGcTabRepo* rp = f->ActivateTabById(id, true); // (review round 4: waits like the Pull answer)
        CGcFollowUp fu(id); // 461: the answer's operation keeps its result (FR-007)
        bool started = rp != nullptr && GcRunPull(f, rp, again, stashed);
        // review round 4 (A-F1): a pull refused here (the tab busy meanwhile) leaves the stash
        if (!started && !stashed.empty() && !f->ClosingAll)
            f->Box(top + L"\n\n" + GcStr(IDS_E_STASHKEPT), MB_OK | MB_ICONEXCLAMATION); }); });
}

// the end of a pull: diverged branches with nothing configured ask (GcPullDivergedAsk)
static std::function<bool(const CGcResult&)> GcPullAfter(CGcFrame* f, int id, CGcPullReq r, std::string stashed)
{
    auto conflicts = GcConflictsAreState(f);
    return [f, id, r, stashed, conflicts](const CGcResult& res)
    {
        if (r.Mode != sgpmUnset || res.Ok() || res.Cancelled || !SalGitPullDiverged(res.Out + res.Err))
            return conflicts(res);
        CGcTabRepo* repo = f->TabById(id);
        if (repo == nullptr)
            return false;
        std::wstring top = repo->Paths.TopLevel;
        // 455 T1 (review round 2): the question waits until no other question is open
        f->WhenNoModal([f, id, r, stashed, top]()
                       { GcPullDivergedAsk(f, id, r, stashed, top); });
        return true;
    };
}

// one pull: [stash] pull [stash pop]; 'stashed' = the token of the stash an earlier step made
// (the pop finds exactly that stash; a clean tree stashes nothing and nothing is popped)
// FETCH_HEAD's start (its lines to merge come first; 64 KiB hold them), whole lines only
// the file of a repository's own path (rev-parse --git-path: per worktree), "" when Git cannot say
static std::wstring GcGitPathFile(const CGcRepoCtx& c, const wchar_t* name)
{
    CGcResult gp = GcRun(c.Make({L"rev-parse", L"--git-path", name}));
    if (!gp.Ok())
        return std::wstring();
    std::wstring path = GcW(SalGitTrimEol(gp.Out));
    if (path.empty())
        return std::wstring();
    if (!(path.size() > 1 && (path[1] == L':' || (path[0] == L'/' && path[1] == L'/') || (path[0] == L'\\' && path[1] == L'\\'))))
        path = c.Top + L"\\" + path;
    for (wchar_t& ch : path)
        if (ch == L'/')
            ch = L'\\';
    return path;
}

static std::string GcReadFetchHead(const std::wstring& path)
{
    std::string s;
    HANDLE h = CreateFileW(GcExact(path).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return s;
    s.resize(65536);
    DWORD n = 0;
    if (!ReadFile(h, &s[0], (DWORD)s.size(), &n, NULL))
        n = 0;
    CloseHandle(h);
    s.resize(n);
    if (n == 65536)
    {
        size_t last = s.rfind('\n');
        s.resize(last == std::string::npos ? 0 : last + 1);
    }
    return s;
}

// false: the pull did not start (its tab went, the tab is busy) - nothing of it ran
// the pull's reading of its "config -z --list": the configuration that decides the pull, the listing
// wiped (458 review round 1, N6: the whole configuration - an inline helper's password too). Review round 2
// (V2-6): the listing is read where it is - "list.Ok() ? list.Out : std::string()" made a temporary copy of
// it, freed unwiped
CSalGitPullConfig GcPullConfigOf(CGcResult& list, const std::string& branch)
{
    static const std::string none;
    CSalGitPullConfig cfg = SalGitPullConfigFromList(list.Ok() ? list.Out : none, branch);
    GcWipe(list.Out);
    return cfg;
}

#ifdef _DEBUG
// 458 review round 2 (V2-6): the test export GcTest458Secrets "pull" - the freed heap blocks that held
// the secret ('masked' XOR 'key') while GcPullConfigOf reads a listing with an inline helper's password
// and an insteadOf address that carries it
void GcTestFreedScanBegin(const unsigned char* masked, size_t n, unsigned char key); // gcprocess.cpp
int GcTestFreedScanEnd(std::string* sizes);

int GcTestPullConfigScan(const unsigned char* masked, size_t n, unsigned char key, std::string* rep)
{
    std::string secret;
    for (size_t i = 0; i < n; i++)
        secret.push_back((char)(masked[i] ^ key));
    CGcResult list;
    list.Started = true;
    list.Exit = 0;
    list.Out.reserve(1024);
    list.Out.append("core.bare\nfalse").append(1, '\0');
    list.Out.append("credential.helper\n!f() { echo password=").append(secret).append("; }; f").append(1, '\0');
    list.Out.append("url.https://").append(secret).append("@h.example/.insteadof\nhttps://h.example/").append(1, '\0');
    list.Out.append("branch.main.merge\nrefs/heads/main").append(1, '\0');
    GcWipe(secret);
    std::string sizes;
    GcTestFreedScanBegin(masked, n, key);
    bool merge = false;
    {
        CSalGitPullConfig cfg = GcPullConfigOf(list, "main");
        merge = cfg.MergeRefs.size() == 1 && cfg.MergeRefs[0] == "refs/heads/main";
    }
    list.Out.shrink_to_fit();
    int hits = GcTestFreedScanEnd(&sizes);
    *rep = "pull parsed=" + std::to_string((int)merge) + " freed-with-secret=" + std::to_string(hits) + " sizes=" + sizes + "\n";
    return hits;
}
#endif

static bool GcRunPull(CGcFrame* f, CGcTabRepo* repo, const CGcPullReq& r, const std::string& stashed)
{
    CGcJob job;
    job.TabId = repo->Id; // 455 T1
    job.OpId = IDS_OP_PULL;
    job.Op = "pull";
    job.Class = gccNetwork;
    job.RefreshHistory = true;
    std::string token = stashed;
    if (r.Stash && token.empty())
    {
        token = GcNewStashToken();
        job.Steps.push_back(GcStashPushStep("pull", token));
    }
    // the repository's configuration decides by itself (pull.rebase=merges, branch.<name>.rebase,
    // Q049); otherwise unset: a fast-forward runs without a question, diverged branches ask
    // afterwards (FR-077)
    bool byConfig = repo->PullConfig != sgpmUnset && r.Mode == repo->PullConfig;
    CSalGitPullAsk ask = byConfig ? sgpaConfig : r.Mode == sgpmRebase ? sgpaRebase
                                             : r.Mode == sgpmMerge    ? sgpaMerge
                                                                      : sgpaFfOnly;
    // 451 (Q2): pull's own children - its fetch (may be cancelled), then its merge / rebase of what
    // the fetch brought - where that is exactly the pull (SalGitPullPlan, research/pull-two-step.md,
    // contracts/git-steps.md §5); else one pull
    CGcRepoCtx ctx = repo->Ctx();
    int tabId = repo->Id;
    CGcResult list = GcRunPumped(ctx.Make({L"config", L"-z", L"--list"})); // 455 P7
    if (f->TabById(tabId) != repo)
        return false;
    CSalGitPullConfig cfg = GcPullConfigOf(list, repo->HeadBranch);
    cfg.Unborn = repo->HeadOid.empty();
    cfg.Upstream = repo->Upstream;
    cfg.InProgress = GcReadRepoState(repo->Paths).Any();
    for (const CSalGitStatusEntry& e : repo->Status.Entries)
    {
        if (e.Kind == sgskUnmerged)
            cfg.InProgress = true;
        else if (e.Kind != sgskUntracked && e.Kind != sgskIgnored && (e.IndexState != '.' || e.WorktreeState != '.'))
            cfg.DirtyTracked = true;
    }
    if (!token.empty())
        cfg.DirtyTracked = false; // the plug-in's own stash put the changes aside first
    // 455 G8: the upstream's remote-tracking ref is gone (the branch was deleted on the remote): the
    // pull runs as one command - Git's own words ("no such ref was fetched"), not the two-step's
    bool upstreamGone = r.Branch.empty() && repo->Upstream.compare(0, 13, "refs/remotes/") == 0 && repo->FindRef(repo->Upstream) == nullptr;
    CSalGitPullPlan plan = list.Ok() && repo->StatusValid && !upstreamGone ? SalGitPullPlan(cfg, ask, r.Remote, r.Branch) : CSalGitPullPlan();
    std::string head = repo->HeadBranch;
    std::string from; // "origin/main": what the pull brings
    if (!r.Branch.empty())
        from = r.Remote + "/" + (r.Branch.compare(0, 11, "refs/heads/") == 0 ? r.Branch.substr(11) : r.Branch);
    else if (!cfg.MergeRefs.empty())
    {
        std::string m = cfg.MergeRefs[0];
        if (m.compare(0, 11, "refs/heads/") == 0)
            m = m.substr(11);
        from = (r.Remote.empty() ? cfg.BranchRemote : r.Remote) + "/" + m;
    }
    // the pull as one command: the fallback, and the GIT_REFLOG_ACTION both steps carry
    std::vector<std::wstring> pullArgs = {L"pull", L"--progress", L"--no-edit"};
    if (!byConfig)
        pullArgs.push_back(r.Mode == sgpmRebase ? L"--rebase" : r.Mode == sgpmMerge ? L"--no-rebase"
                                                                                    : L"--ff-only");
    if (!r.Remote.empty())
    {
        pullArgs.push_back(L"--end-of-options");
        pullArgs.push_back(GcW(r.Remote));
        if (!r.Branch.empty())
            pullArgs.push_back(GcW(r.Branch));
    }
    if (plan.TwoSteps)
    {
        std::vector<std::string> pu8;
        for (const std::wstring& a : pullArgs)
            pu8.push_back(GcU8(a));
        std::wstring reflog = GcW(SalGitPullReflogAction(pu8));
        auto forkPoint = std::make_shared<std::string>();
        CGcJobStep fetch;
        for (const std::string& a : SalGitPullStepA(plan))
            fetch.Args.push_back(GcW(a));
        fetch.Env.push_back({L"GIT_REFLOG_ACTION", reflog});
        fetch.Title = GcFormatStr(IDS_PW_ST_DOWNLOAD, GcW(plan.FetchRemote).c_str());
        // before the fetch, read now (the plan used the tab's last refresh - review 451): still on the
        // branch the plan is for; a rebase without an autostash needs a clean tree, as the pull checks
        // first; the fork point, as the pull reads it (the branch's short name, as pull passes it)
        bool rebase = plan.RebasePath, needClean = plan.RebasePath && plan.AsRebase == "--no-autostash" && token.empty();
        std::string forkRef = plan.ForkRef, upstream = repo->Upstream;
        bool byUpstream = r.Branch.empty();
        fetch.Prepare = [forkPoint, forkRef, head, rebase, needClean, upstream, byUpstream](const CGcRepoCtx& c, std::vector<std::wstring>*, std::string* error)
        {
            CGcResult hr = GcRun(c.Make({L"symbolic-ref", L"-q", L"HEAD"}));
            if (!hr.Ok() || SalGitTrimEol(hr.Out) != "refs/heads/" + head)
            {
                *error = GcU8(GcFormatStr(IDS_E_PULLBRANCHMOVED, GcW(head).c_str()));
                return false;
            }
            // pull's own refusals before it fetches, read now (round 2: the plan's came from the
            // tab's last refresh): unmerged files, a merge not concluded
            // (Git's hints only while advice.resolveConflict is not off - review 451 round 3)
            CGcResult adv = GcRun(c.Make({L"config", L"--type=bool", L"advice.resolveConflict"}));
            bool hints = !(adv.Ok() && SalGitTrimEol(adv.Out) == "false");
            CGcResult un = GcRun(c.Make({L"ls-files", L"-u"}));
            if (un.Ok() && !SalGitTrimEol(un.Out).empty())
            {
                *error = "error: Pulling is not possible because you have unmerged files.\n";
                if (hints)
                    *error += "hint: Fix them up in the work tree, and then use 'git add/rm <file>'\nhint: as appropriate to mark resolution and make a commit.\n";
                *error += "fatal: Exiting because of an unresolved conflict.";
                return false;
            }
            // as pull: the file's existence, not a valid commit in it (review 451 round 3)
            std::wstring mh = GcGitPathFile(c, L"MERGE_HEAD");
            if (!mh.empty() && GetFileAttributesW(GcExact(mh).c_str()) != INVALID_FILE_ATTRIBUTES)
            {
                *error = "error: You have not concluded your merge (MERGE_HEAD exists).\n";
                if (hints)
                    *error += "hint: Please, commit your changes before merging.\n";
                *error += "fatal: Exiting because of unfinished merge.";
                return false;
            }
            // the upstream the plan read (the fork point and what is merged follow it)
            if (byUpstream)
            {
                CGcResult ur = GcRun(c.Make({L"for-each-ref", L"--format=%(upstream)", L"--end-of-options", GcW("refs/heads/" + head)}));
                if (ur.Ok() && SalGitTrimEol(ur.Out) != upstream)
                {
                    *error = GcU8(GcStr(IDS_E_PULLCHANGED));
                    return false;
                }
            }
            if (needClean)
            {
                // as pull: both checks, its words; an external diff tool never decides (--no-ext-diff);
                // the index by plumbing, which counts an intent-to-add entry as pull does (review 451
                // round 3: porcelain diff --cached hides it)
                bool unstaged = !GcRun(c.Make({L"diff", L"--quiet", L"--no-ext-diff", L"--ignore-submodules"})).Ok();
                bool staged = !GcRun(c.Make({L"diff-index", L"--cached", L"--quiet", L"--ignore-submodules", L"HEAD", L"--"})).Ok();
                if (unstaged || staged)
                {
                    *error = unstaged ? "error: cannot pull with rebase: You have unstaged changes." : "error: cannot pull with rebase: Your index contains uncommitted changes.";
                    if (unstaged && staged)
                        *error += "\nerror: additionally, your index contains uncommitted changes.";
                    *error += "\nerror: Please commit or stash them.";
                    return false;
                }
            }
            forkPoint->clear();
            if (rebase && !forkRef.empty())
            {
                CGcResult fp = GcRun(c.Make({L"merge-base", L"--fork-point", L"--end-of-options", GcW(forkRef), GcW(head)}));
                if (fp.Ok())
                    *forkPoint = SalGitTrimEol(fp.Out);
            }
            return true; // no fork point: the pull rebases onto what it fetched
        };
        job.Steps.push_back(fetch);
        CGcJobStep m;
        if (plan.RebasePath)
        {
            m.Args = {L"rebase"}; // (decided after the fetch)
            m.Title = GcFormatStr(IDS_PW_ST_REBASE, GcW(head).c_str(), GcW(from).c_str());
        }
        else if (plan.MergeFf == "--ff-only")
        {
            m.Args = {L"merge", L"--ff-only", L"FETCH_HEAD"};
            m.Title = GcFormatStr(IDS_PW_ST_FF, GcW(head).c_str(), GcW(from).c_str());
        }
        else
        {
            m.Args = {L"merge", L"FETCH_HEAD"};
            m.Title = GcFormatStr(IDS_PW_ST_MERGE, GcW(from).c_str(), GcW(head).c_str());
        }
        m.Prepare = [plan, forkPoint](const CGcRepoCtx& c, std::vector<std::wstring>* args, std::string* error)
        {
            // what the fetch brought - FETCH_HEAD's line to merge, as the pull reads it (review 451:
            // "rev-parse FETCH_HEAD" takes the first line even when it is not for merging) - and
            // whether HEAD can fast-forward to it
            std::wstring path = GcGitPathFile(c, L"FETCH_HEAD");
            std::vector<std::string> oids = !path.empty() ? SalGitFetchHeadMergeOids(GcReadFetchHead(path)) : std::vector<std::string>();
            if (oids.size() != 1)
            {
                *error = oids.empty() ? "There is no candidate for merging among the refs that you just fetched."
                                      : "fatal: Cannot merge or rebase onto multiple branches.";
                return false;
            }
            std::string oid = oids[0];
            bool canFf = GcRun(c.Make({L"merge-base", L"--is-ancestor", L"HEAD", GcW(oid)})).Ok();
            bool forkInMh = !forkPoint->empty() && GcRun(c.Make({L"merge-base", L"--is-ancestor", GcW(*forkPoint), GcW(oid)})).Ok();
            args->clear();
            for (const std::string& a : SalGitPullStepB(plan, oid, canFf, *forkPoint, forkInMh))
                args->push_back(GcW(a));
            return true;
        };
        m.Env.push_back({L"GIT_REFLOG_ACTION", reflog});
        m.Env.push_back({L"GIT_EDITOR", L"true"});
        job.Steps.push_back(m);
    }
    else
    {
        CGcJobStep p;
        p.Args = pullArgs;
        p.Env.push_back({L"GIT_EDITOR", L"true"});
        // the window says why this pull is one step that cannot be stopped (FR-017)
        if (!plan.Why.empty())
        {
            p.NoCancelId = IDS_PW_NOCANCEL_PULL;
            p.NoCancelArg = GcW(plan.Why);
        }
        if (!from.empty())
            p.Title = GcFormatStr(IDS_PW_ST_PULL1, GcW(from).c_str(), GcW(head).c_str());
        job.Steps.push_back(p);
    }
    if (!token.empty())
    {
        job.Steps.push_back(GcStashPopStep(token));
        job.StashToken = token;
    }
    job.After = GcPullAfter(f, repo->Id, r, token);
    return GcRunJob(f, job);
}

// 507: a push of the local branch 'branch' with its tags (specs/507-push-tags-lightweight/contracts/
// push-tags.md C1): right before the push, on the worker, the local tags in the branch are named
// explicitly - lightweight and annotated alike (--follow-tags pushed only annotated ones: a tag made
// without a message stayed local while the push said it worked); never all tags, never forced. Git
// keeps a tag the remote has and refuses one it has for another object (the run fails, naming it).
static void GcPushTagsStep(CGcJobStep* st, const std::string& branch)
{
    st->ReportsTags = true;
    std::wstring merged = GcW("--merged=refs/heads/" + branch);
    st->Prepare = [merged](const CGcRepoCtx& c, std::vector<std::wstring>* args, std::string* error)
    {
        // the chosen first, then all: a tag made between the two reads is excluded, never sent along
        CGcResult ch = GcRun(c.Make({L"for-each-ref", merged, L"--format=%(refname)", L"refs/tags/"}));
        CGcResult al = GcRun(c.Make({L"for-each-ref", L"--format=%(refname)", L"refs/tags/"}));
        for (const CGcResult* r : {&ch, &al})
            if (!r->Ok() || r->OutCut)
            {
                // nothing is sent: the push without its tags would look like the old silent success
                std::wstring m = r->OutCut ? std::wstring() : r->Message();
                *error = !m.empty() ? GcU8(m) : "fatal: the tags of the branch could not be read (git for-each-ref)";
                return false;
            }
        CSalGitPushTagPlan plan = SalGitPushTagPlan(SalGitLines(al.Out), SalGitLines(ch.Out));
        if (plan.Mode == sgptTooMany)
        {
            *error = GcU8(GcFormatStr(IDS_E_PUSHTAGSTOOMANY, (int)plan.Count));
            return false;
        }
        for (const std::string& a : plan.Args)
            args->push_back(GcW(a));
        return true;
    };
}

// a confirmed force push bound to the remote commit the window shows (FR-079): the confirmation
// names the commits the remote branch loses; refused for a protected branch
static void GcForcePush(CGcFrame* f, CGcTabRepo* repo, const CGcPushReq& r)
{
    int tabId = repo->Id;
    std::string rb = r.RemoteBranch.empty() ? r.Branch : r.RemoteBranch;
    // Q047: the branch on the remote is what a force push rewrites (its name may differ)
    if (!GcConfigGet().Options.AllowForcePush || GcProtectedRefused(f, repo, rb) || GcProtectedRefused(f, repo, r.Branch))
        return;
    const CSalGitRef* seen = repo->FindRef("refs/remotes/" + r.Remote + "/" + rb);
    const CSalGitRef* local = repo->FindRef("refs/heads/" + r.Branch);
    std::string seenOid = seen != nullptr ? seen->Oid : std::string();
    std::wstring lost;
    if (!seenOid.empty() && local != nullptr)
    {
        CGcRepoCtx ctx = repo->Ctx();
        CGcRun run = ctx.Make({L"log", L"--format=%h  %s", L"-n", L"21", GcW(seenOid), L"^" + GcW(local->Oid), L"--"});
        local = nullptr;                  // (a refresh may end during the read: no pointer into the tab's refs after it)
        CGcResult res = GcRunPumped(run); // 455 P7
        int n = 0;
        for (const std::string& l : SalGitLines(res.Out))
        {
            if (l.empty())
                continue;
            if (++n > 20)
            {
                lost += L"...\n";
                break;
            }
            lost += L"  " + GcW(l) + L"\n";
        }
    }
    if (lost.empty())
        lost = L"  " + GcStr(IDS_L_FORCE_NOLOSS) + L"\n";
    if (!GcAsk(f, GcFormatStr(IDS_Q_FORCEPUSH, GcW(r.Branch).c_str(), GcW(r.Remote + "/" + rb).c_str(), lost.c_str()), IDS_BTN_FORCEPUSH, 2, true))
        return;
    if (f->TabById(tabId) == nullptr)
        return; // (closed during the question)
    std::vector<std::wstring> a = {L"push", L"--progress"};
    if (r.SetUpstream)
        a.push_back(L"--set-upstream");
    if (r.Tags && r.Branch.empty())
        a.push_back(L"--follow-tags"); // (no branch to choose the tags by: as before 507)
    a.push_back(GcW(SalGitLeaseArg(rb, seenOid)));
    a.push_back(L"--force-if-includes");
    a.push_back(L"--end-of-options");
    a.push_back(GcW(r.Remote));
    a.push_back(GcW("refs/heads/" + r.Branch + ":refs/heads/" + rb));
    CGcJob job;
    job.TabId = tabId; // 455 T1: the tab the question was about, never the active one
    job.OpId = IDS_OP_PUSH;
    job.Class = gccNetwork;
    job.RefreshHistory = true;
    CGcJobStep st;
    st.Args = a;
    if (r.Tags && !r.Branch.empty())
        GcPushTagsStep(&st, r.Branch); // 507: the tags unforced, only the branch under its lease
    job.Steps.push_back(st);
    GcRunJob(f, job);
}

// the question of a push the remote refused (Pull, a force push where allowed, Cancel), asked for
// its own tab (T1)
static void GcPushRejectedAsk(CGcFrame* f, int id, CGcPushReq r)
{
    CGcTabRepo* repo = f->ActivateTabById(id, true); // 455 T1: the question shows its own tab
    if (repo == nullptr)
        return;
    std::string rb = r.RemoteBranch.empty() ? r.Branch : r.RemoteBranch;
    CGcForm form;
    form.Title = GcStr(IDS_G_PUSH_TITLE);
    form.IconKind = 2;
    form.WidthDip = 460;
    form.AddText(GcFormatStr(IDS_Q_PUSHREJECTED, GcW(r.Remote + "/" + rb).c_str(), GcW(r.Branch).c_str()));
    form.AddButton(IDOK, GcStr(IDS_BTN_PULL));
    bool force = GcConfigGet().Options.AllowForcePush && !r.Branch.empty() &&
                 !SalGitBranchProtected(repo->Settings.Protected, r.Branch) && !SalGitBranchProtected(repo->Settings.Protected, rb) &&
                 repo->FindRef("refs/remotes/" + r.Remote + "/" + rb) != nullptr; // the lease's ref (round 8)
    if (force)
        form.AddButton(100, GcStr(IDS_BTN_FORCEPUSH));
    form.AddButton(IDCANCEL, GcStr(IDS_BTN_CANCEL));
    if (force)
        form.LeftButtons = {100};
    int b;
    {
        CGcModalScope modal;
        b = form.Show(f->HWindow);
    }
    if (b == IDOK)
        GcPostLater(f, [f, id]()
                    { f->WhenNoModal([f, id]()
                                     {
                CGcFollowUp fu(id); // 461: the answer's operation keeps its result
                if (f->ActivateTabById(id, true) != nullptr) // (CM_PULL takes the active tab)
                    f->OnCommand(CM_PULL, NULL, 0); }); });
    else if (b == 100)
        GcPostLater(f, [f, id, r]()
                    { f->WhenNoModal([f, id, r]()
                                     {
                // review round 4: its question (the commits that would be lost) waits like the
                // Pull answer and shows its own tab
                CGcTabRepo* rp = f->ActivateTabById(id, true);
                CGcFollowUp fu(id); // 461: the answer's operation keeps its result
                if (rp != nullptr)
                    GcForcePush(f, rp, r); }); });
}

// a push the remote refused because it has commits we do not (FR-078): explained, with Pull and -
// where allowed - a force push; never retried with force on its own
static std::function<bool(const CGcResult&)> GcPushAfter(CGcFrame* f, int id, CGcPushReq r)
{
    return [f, id, r](const CGcResult& res)
    {
        if (res.Ok() || res.Cancelled || !SalGitPushRejectedBehind(res.Out + res.Err))
            return false;
        // the question is about this branch on a known remote: another rejected branch of a
        // push.default=matching push, or no remote known, shows Git's own message (review 451 round 6)
        std::string dst;
        if (r.Remote.empty() || r.Branch.empty() || !SalGitPushRejectedIncludes(res.Out + res.Err, r.Branch, &dst))
            return false;
        // the question and its force push only for the branch derived here, when Git's line names
        // exactly it and its remote-tracking ref is there for the lease; a push mapping, another
        // fetch refspec or a shortened "refs/remotes/..." name (Git's status line strips it) shows
        // Git's own message (review 451 rounds 7-8: the force push went to another ref or created one)
        std::string derived = r.RemoteBranch.empty() ? r.Branch : r.RemoteBranch;
        if (!dst.empty() && dst != derived)
            return false;
        if (f->TabById(id) == nullptr)
            return false;
        // 455 T1 (review round 2): the question waits until no other question is open
        f->WhenNoModal([f, id, r]()
                       { GcPushRejectedAsk(f, id, r); });
        return true;
    };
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
    // 462 (FR-014): Esc during a drag of a tab cancels the drag only (the keyboard focus is not on
    // the strip - the key arrives here as the accelerator)
    if (id == CM_ESCAPE && TabStrip.CancelDrag())
        return;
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
    // 452: a recent item of the start panel - the path it shows (the list may have changed since);
    // chosen on the "New Tab" page it takes the page's place
    if (id >= CM_W_RECENT0 && id < CM_W_RECENT0 + GC_RECENT_MAX)
    {
        int i = Welcome.ItemOf(id);
        if (i >= 0)
            OpenPath(Welcome.Items[i].Path, true, ActiveSerial());
        return;
    }
    if (repo == nullptr && !CmdEnabled(id))
        return;
    // 461 (FR-018, FR-022): a key, a menu item or a button of a command acting on a locked repository
    // does nothing (the toolbar and the menus show it disabled); the strip's and the window's own
    // commands go on (CmdEnabled lists them before the repository's)
    if (repo != nullptr && id >= CM_NEWTAB && RepoLocked(repo) && !CmdEnabled(id))
    {
        MessageBeep(MB_OK);
        return;
    }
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
    case CM_NEWTAB: // 452: the "New Tab" page - 459: always without a folder line (FR-022); off on the page
    {
        std::wstring none;
        ShowPage(&none);
        return;
    }
    case CM_OPENREPO:
    case CM_B_WELCOME_OPEN:
    {
        // 452: the panel's item carries the page's serial (the repository replaces the page);
        // the picker starts in the page's folder, else next to the repository in view
        unsigned serial = id == CM_B_WELCOME_OPEN ? ActiveSerial() : 0;
        CGcTabRepo* ctx = ContextRepo();
        std::wstring start = PageActive() && !Page.Folder.empty() ? Page.Folder
                             : ctx != nullptr                     ? SalGitParentFolder(ctx->Paths.TopLevel)
                                                                  : std::wstring();
        std::wstring folder;
        {
            CGcModalScope modal;
            folder = GcPickFolder(HWindow, GcStr(IDS_L_SELECTFOLDER), start);
        }
        if (!folder.empty())
            OpenPath(folder, true, serial);
        return;
    }
    case CM_CLONE:
    case CM_B_WELCOME_CLONE:
        GcCloneDialog(this, id == CM_B_WELCOME_CLONE ? ActiveSerial() : 0);
        return;
    case CM_INIT:
    case CM_B_WELCOME_INIT:
        // 452: on a page shown for a folder, that folder is the one to create the repository in
        GcInitDialog(this, PageActive() ? Page.Folder : std::wstring(), id == CM_B_WELCOME_INIT ? ActiveSerial() : 0);
        return;
    case CM_W_REMOVERECENT: // 452: the start panel's focused recent item
        Welcome.RemoveFocused();
        return;
    case CM_CLOSETAB:
        if (PageActive()) // 452: Ctrl+W on the page closes it
            ClosePage();
        else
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
        DWORD ae = GcAsync(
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
        if (ae != 0) // (458 review round 1, V1-4: no worker - the progress ends with the reason)
            ShowError(IDS_OP_REFRESH, GcAsyncFailText(ae));
        return;
    }
    // the progress strip's commands act on what it shows - also in a window without a repository
    // (the "New Tab" page: 452 moved them before the repository check below)
    case CM_B_DETAILS:
    {
        if (StripRun && !ErrorShown)
        {
            // 451: the run's window (the error view of a failure), activated: the user asked
            GcProgressShowRun(this, StripRun, true);
            return;
        }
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
        if (StripRun && !ErrorShown)
            GcCopyText(HWindow, StripRun->Message);
        else
            GcCopyText(HWindow, ErrorText);
        return;
    case CM_B_CANCEL:
        // exactly the run the strip shows (451 S8); never a local write (D3)
        if (StripRun)
            CancelRun(StripRun);
        return;
    case CM_PROGRESS_SHOW:
        if (std::shared_ptr<CGcOpRun> r = ShownRun())
            GcProgressShowRun(this, r, true);
        return;
    case CM_B_CLOSEPANEL:
    case CM_ESCAPE:
        // Esc never cancels an operation (FR-020) and never closes a run's result the user has
        // not seen (S11); it closes the window's own error panel as before
        if (ErrorShown)
        {
            ErrorShown = false;
            StripSig.clear();
            UpdateProgressStrip();
            return;
        }
        if (id == CM_B_CLOSEPANEL && StripRun)
            AckRun(StripRun);
        if (id == CM_ESCAPE && PageActive()) // 452: Esc on the page closes it (FR-007)
        {
            // 459 (review 1, SHOULD-1): on the page that is the only tab Esc would close the window;
            // a run's result shown and not acknowledged (a failed clone) stays (S11) - Ctrl+W and the
            // tab's close button still close it
            if (Tabs.empty() && ShownRun() != nullptr)
                return;
            ClosePage();
        }
        return;
    case CM_MOVETABLEFT: // 462 (FR-017): Ctrl+Shift+PgUp / PgDn - the active repository tab one place
    case CM_MOVETABRIGHT:
    {
        int to = PageActive() ? -1 : SalGitTabMoveTarget(Active, id == CM_MOVETABLEFT ? -1 : 1, (int)Tabs.size());
        if (to >= 0)
            MoveTab(Active, to, false);
        return;
    }
    case CM_NEXTTAB:
    case CM_PREVTAB:
    {
        // 452: over the strip - the "New Tab" page included
        int n = SalGitStripCount((int)Tabs.size(), Page.Exists);
        if (n > 1)
            ActivateStrip(SalGitStripCycle(TabStrip.Active, n, id == CM_PREVTAB));
        return;
    }
    case CM_GITDOCS:
    case CM_LFSDOCS:
    {
        CGcModalScope modal; // 455 P9: the shell may pump messages - a close waits for its end (rule 143)
        if (!GcProbeShellCall(HWindow))
            // plain path: a web address of the program
            ShellExecuteW(HWindow, L"open", GcStr(id == CM_GITDOCS ? IDS_L_GITLINK : IDS_L_LFSLINK).c_str(), NULL, NULL, SW_SHOWNORMAL);
        return;
    }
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
    case CM_B_TRUST:
    {
        if (!repo->Untrusted || repo->Findings.empty())
            return;
        CGcForm form;
        form.Title = GcStr(IDS_G_TRUST_TITLE);
        form.IconKind = 2;
        form.WidthDip = 540;
        form.AddText(GcFormatStr(IDS_G_TRUST_TEXT, repo->Paths.TopLevel.c_str()));
        std::vector<std::wstring> items;
        for (const CSalGitTrustFinding& fd : repo->Findings)
            items.push_back(GcFindingText(fd));
        form.AddList(std::wstring(), items, (std::min)(8, (int)items.size() + 1));
        form.AddText(GcStr(IDS_G_TRUST_HINT), GcPal().Text2);
        form.AddButton(100, GcNoMnemonic(GcStr(IDS_B_TRUST)));
        form.AddButton(IDCANCEL, GcStr(IDS_BTN_CANCEL));
        int b;
        {
            CGcModalScope modal;
            b = form.Show(HWindow);
        }
        if (b != 100)
            return;
        repo->Settings.Trust = SalGitTrustHash(repo->Findings);
        repo->Untrusted = false;
        repo->Neutralize.clear();
        repo->Live.reset();
        repo->Findings.clear();
        GcSaveRepoSettings(repo);
        UpdateBanner();
        Refresh(repo, true);
        return;
    }
    case CM_B_STOPREADS:
        // stop the reads of every tab (writes are never stopped); the tabs refresh on the next change
        for (auto& t : Tabs)
        {
            t->Cancel->Cancel();
            t->Cancel = std::make_shared<CGcCancel>(); // later reads run again (running ones keep the old flag)
            t->Stale = true;
            t->StaleAsk = true; // (503: no change may come - the banner asks for F5 as before)
        }
        ReadsStalled = false;
        UpdateBanner();
        return;
    case CM_B_CREATEBRANCH:
        CtxOid = repo->HeadOid;
        OnCommand(CM_BRANCHHERE, NULL, 0);
        return;
    case CM_B_OPTIMIZE:
        OnCommand(CM_OPTIMIZE, NULL, 0);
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
            GcAsyncSay(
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
                    SetCommitText(w.c_str());
                },
                [this](const std::wstring& t)
                { ShowInfo(t); });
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
        // the last 20 messages of this repository: one picked replaces the text of the box
        std::vector<std::wstring> recent = GcLoadMessages(repo);
        HMENU rm = NULL;
        if (!recent.empty())
        {
            rm = CreatePopupMenu();
            for (size_t i = 0; i < recent.size(); i++)
            {
                std::wstring first = recent[i].substr(0, recent[i].find_first_of(L"\r\n"));
                if (first.size() > 72)
                {
                    size_t cut = 72;
                    if (IS_LOW_SURROGATE(first[cut])) // never half a character
                        cut--;
                    first = first.substr(0, cut) + L"\x2026";
                }
                for (size_t k = 0; k < first.size(); k++)
                    if (first[k] == L'&')
                        first.insert(k++, 1, L'&');
                GcMenuAdd(rm, 100 + (int)i, first);
            }
            GcMenuAddSep(m);
            GcMenuAddSub(m, rm, GcStr(IDS_S_RECENTMSGS));
        }
        POINT pt = GcDropPoint(this, from, id);
        int cmd = GcTrackMenu(m, HWindow, pt.x, pt.y);
        DestroyMenu(m); // (with the submenu)
        if (cmd >= 100 && cmd < 100 + (int)recent.size())
        {
            std::wstring t = recent[cmd - 100];
            std::wstring crlf;
            for (size_t k = 0; k < t.size(); k++)
            {
                if (t[k] == L'\n' && (k == 0 || t[k - 1] != L'\r'))
                    crlf += L'\r';
                crlf += t[k];
            }
            SetCommitText(crlf.c_str());
            repo->DraftMessage = t;
            GcSaveDraft(repo);
        }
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
        GcPostMainRequest(gmrShowInPanel, repo->Paths.PanelTop.empty() ? repo->Paths.TopLevel : repo->Paths.PanelTop); // 455 H1
        return;
    case CM_EXPLORER:
    {
        std::wstring top = repo->Paths.TopLevel; // (the call may pump messages: no pointer into the tab)
        CGcModalScope modal;                     // 455 P9 (rule 143)
        if (SalPathWin32AltersW(top.c_str()))    // 545: Explorer would show another folder
            ShowInfo(GcAlteredText(top));
        else if (!GcProbeShellCall(HWindow))
            // plain path: a folder Windows reads as another one was refused above
            ShellExecuteW(HWindow, L"open", top.c_str(), NULL, NULL, SW_SHOWNORMAL);
        return;
    }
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
    case CM_SIGNIN:
    {
        int tabId = repo->Id;
        GcSignInDialog(this, tabId, std::string());
        // (the band's background sign-in failure is the user's to try again: it goes)
        if (CGcTabRepo* r = TabById(tabId))
        {
            r->BgSignIn.clear();
            UpdateBanner();
        }
        return;
    }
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
        r.Mode = GcEffectivePullMode(repo);
        r.Stash = repo->Settings.StashBeforePull != FALSE;
        if (GcConfigGet().Options.QuickSync && repo->Upstream.compare(0, 11, "refs/heads/") == 0)
            r.Remote.clear(); // 455 G3: a local upstream (remote "."): Git's own `git pull`
        if (!GcConfigGet().Options.QuickSync || repo->Upstream.empty())
        {
            if (!GcPullDialog(this, &r))
                return;
            // the stash answer is remembered (FR-077a); the mode choice was for this pull only (Q049)
            repo->Settings.StashBeforePull = r.Stash;
            GcSaveRepoSettings(repo);
        }
        GcRunPull(this, repo, r, std::string());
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
        GcPushDefaults(repo, branch, &r.Remote, &r.RemoteBranch); // 455 G4: where Git would push it
        const CSalGitRef* lr = repo->FindRef("refs/heads/" + branch);
        r.SetUpstream = lr == nullptr || lr->Upstream.empty();
        bool quick = GcConfigGet().Options.QuickSync && lr != nullptr && !lr->Upstream.empty() && branch == repo->HeadBranch;
        if (!quick && !GcPushDialog(this, branch, &r))
            return;
        if (r.Force)
        {
            GcForcePush(this, repo, r);
            return;
        }
        std::vector<std::wstring> a = {L"push", L"--progress"};
        if (r.SetUpstream)
            a.push_back(L"--set-upstream");
        // 507: with a local branch its tags are named by the step's Prepare; without one (nothing
        // to choose the tags by) Git's own --follow-tags as before
        bool tagsNamed = r.Tags && !quick && !r.Branch.empty();
        if (r.Tags && !tagsNamed)
            a.push_back(L"--follow-tags");
        if (!quick)
        {
            a.push_back(L"--end-of-options");
            a.push_back(GcW(r.Remote));
            if (!r.Branch.empty())
                a.push_back(GcW("refs/heads/" + r.Branch + ":refs/heads/" + (r.RemoteBranch.empty() ? r.Branch : r.RemoteBranch)));
        }
        else
        {
            // the quick push goes where Git pushes (pushRemote / pushDefault / push.default - review
            // 451 rounds 5-6): named for the rejection's explanation and its force push; none known,
            // no force push to a guessed remote
            if (lr == nullptr || !SalGitPushDest(branch, lr->Push, lr->PushRemote, &r.Remote, &r.RemoteBranch))
                r.Remote.clear(), r.RemoteBranch.clear();
        }
        CGcJob job;
        job.OpId = IDS_OP_PUSH;
        job.Class = gccNetwork;
        job.RefreshHistory = true;
        CGcJobStep s;
        s.Args = a;
        if (tagsNamed)
            GcPushTagsStep(&s, r.Branch);
        job.Steps.push_back(s);
        job.After = GcPushAfter(this, repo->Id, r);
        GcRunJob(this, job);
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
        if (!GcPickRefDialog(this, IDS_OP_CHECKOUT, IDS_L_PICKCHECKOUT, 1 | 2 | 4, &ref, IDS_BTN_CHECKOUT))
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
            GcCheckoutJob(this, {L"switch", L"--no-guess", L"--end-of-options", GcW(ref.substr(11))});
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
            GcCheckoutJob(this, {L"switch", L"--detach", L"--end-of-options", GcW(ref)});
            return;
        }
        if (ref.empty())
            return;
        // 455 G8: text typed in the Checkout dialog that is no listed ref: a branch, remote-tracking
        // branch or tag of that name first (the list may predate a refresh - "main" is never a
        // detached checkout), else the commit it names (a commit id, "HEAD~2"), detached; else
        // Git's own message (449 did nothing at all)
        {
            int tabId = repo->Id;
            for (const std::string& full : SalGitTypedRefCandidates(ref))
            {
                CGcResult sr = GcRunPumped(repo->Ctx().Make({L"show-ref", L"--verify", L"--quiet", GcW(full)})); // 455 P7
                repo = TabById(tabId);
                if (repo == nullptr || repo != Repo())
                    return; // (closed or no longer shown after the read: CM_CHECKOUTREF takes the active tab)
                if (sr.Ok())
                {
                    CtxRef = full;
                    OnCommand(CM_CHECKOUTREF, NULL, 0);
                    return;
                }
            }
            CGcResult rv = GcRunPumped(repo->Ctx().Make({L"rev-parse", L"--verify", L"--end-of-options", GcW(ref + "^{commit}")})); // 455 P7
            std::string oid = SalGitTrimEol(rv.Out);
            if (!rv.Ok() || !SalGitIsHexOid(oid))
            {
                ShowError(IDS_OP_CHECKOUT, rv.Message());
                return;
            }
            if (!GcAsk(this, GcFormatStr(IDS_Q_DETACH, GcW(ref).c_str()), IDS_BTN_RUN))
                return;
            GcCheckoutJob(this, {L"switch", L"--detach", L"--end-of-options", GcW(oid)});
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
            GcCheckoutJob(this, {L"switch", L"--no-guess", L"--end-of-options", GcW(branches.front())});
            return;
        }
        if (!GcAsk(this, GcFormatStr(IDS_Q_DETACH, GcW(oid.substr(0, 7)).c_str()), IDS_BTN_RUN))
            return;
        GcCheckoutJob(this, {L"switch", L"--detach", L"--end-of-options", GcW(oid)});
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
                GcCheckoutJob(this, {L"switch", L"--no-guess", L"--end-of-options", GcW(r.Name)});
                return;
            }
        std::string name;
        if (!GcNameDialog(this, IDS_M_CHECKOUTREMOTE, IDS_L_LOCALNAME, local, &name))
            return;
        GcCheckoutJob(this, {L"switch", L"-c", GcW(name), L"--track", L"--end-of-options", GcW(ref)});
        return;
    }
    case CM_TRACKREMOTE:
    {
        std::string branch = CtxRef.compare(0, 11, "refs/heads/") == 0 ? CtxRef.substr(11) : repo->HeadBranch;
        std::string ref;
        if (branch.empty() || !GcPickRefDialog(this, IDS_M_TRACKREMOTE, IDS_L_PICKUPSTREAM, 2, &ref))
            return;
        // 455 S6: the full ref (a local branch named "origin/x" would win over the short name) and the
        // branch after the end of the options (a name starting with "-")
        GcSimpleJob(this, IDS_OP_CONFIG, {L"branch", L"--set-upstream-to=" + GcW(ref), L"--end-of-options", GcW(branch)});
        return;
    }
    case CM_MERGE:
    case CM_MERGEINTO:
    {
        std::string target = id == CM_MERGEINTO ? GcContextTarget(this) : std::string();
        // picked in the Merge dialog (its button says Merge): no second question (V2-08)
        bool picked = target.empty();
        if (picked && !GcPickRefDialog(this, IDS_OP_MERGE, IDS_L_PICKMERGE, 1 | 2 | 4, &target, IDS_BTN_MERGE))
            return;
        std::wstring into = repo->HeadBranch.empty() ? L"HEAD" : GcW(repo->HeadBranch);
        bool autostash;
        if ((!picked && !GcAsk(this, GcFormatStr(IDS_Q_MERGE, GcTargetText(target).c_str(), into.c_str()), IDS_BTN_MERGE)) ||
            !GcAutostashAsked(this, repo, IDS_OP_MERGE, &autostash))
            return;
        CGcJob job;
        job.OpId = IDS_OP_MERGE;
        job.Op = "merge";
        job.RefreshHistory = true;
        std::string name = target;
        for (const char* pre : {"refs/heads/", "refs/remotes/"})
        {
            size_t pl = strlen(pre);
            if (name.compare(0, pl, pre) != 0)
                continue;
            std::string shortName = name.substr(pl);
            int same = 0;
            for (const char* other : {"refs/heads/", "refs/remotes/", "refs/tags/"})
                if (repo->FindRef(other + shortName) != nullptr)
                    same++;
            if (same == 1)
                name = shortName;
            break;
        }
        CGcJobStep s;
        s.Args = {L"merge", L"--no-edit"};
        if (autostash)
            s.Args.push_back(L"--autostash");
        s.Args.insert(s.Args.end(), {L"--end-of-options", GcW(name)});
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
        if (target.empty() && !GcPickRefDialog(this, IDS_OP_REBASE, IDS_L_PICKREBASE, 1 | 2 | 4, &target, IDS_BTN_REBASE))
            return;
        if (repo->HeadBranch.empty())
            return;
        std::wstring b = GcW(repo->HeadBranch), t = GcTargetText(target);
        bool autostash;
        if (!GcAsk(this, GcFormatStr(IDS_Q_REBASE, b.c_str(), t.c_str()), IDS_BTN_REBASE, 2) ||
            !GcPushedRewriteOk(this, repo, target, IDS_BTN_REBASE) || !GcAutostashAsked(this, repo, IDS_OP_REBASE, &autostash))
            return;
        CGcJob job;
        job.OpId = IDS_OP_REBASE;
        job.Op = "rebase";
        job.RefreshHistory = true;
        CGcJobStep s;
        s.Args = {L"rebase"};
        if (autostash)
            s.Args.push_back(L"--autostash");
        s.Args.insert(s.Args.end(), {L"--end-of-options", GcW(target)});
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
            // 455 G6: the message as typed - a line starting with "#" (an issue number) is kept
            s.Args = {L"tag", L"-a", L"--cleanup=whitespace", L"-F", L"-", L"--end-of-options", GcW(r.Name), GcW(target)};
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
        CGcJob job;
        job.OpId = IDS_OP_STASH;
        job.RefreshHistory = true;
        CGcJobStep st;
        st.Args = a;
        job.Steps.push_back(st);
        job.After = [this](const CGcResult& res)
        {
            // 455 G8: Git puts nothing aside and says so on its output - not a silent success
            if (res.Ok() && (res.Out + res.Err).find("No local changes to save") != std::string::npos)
            {
                ShowInfo(GcStr(IDS_I_STASHNOTHING));
                return true;
            }
            return false;
        };
        GcRunJob(this, job);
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
        for (const CSalGitStash& x : repo->Stashes)
            if (x.Ref == ref)
                s.VerifyRef = ref, s.VerifyOid = x.Oid;
        job.Steps.push_back(s);
        job.After = GcConflictsAreState(this);
        GcRunJob(this, job);
        return;
    }
    case CM_STASHDROP:
    {
        // a copy: a refresh finishing while the question is open replaces repo->Stashes
        CSalGitStash stash;
        bool found = false;
        for (const CSalGitStash& s : repo->Stashes)
            if (s.Ref == CtxRef)
            {
                stash = s;
                found = true;
            }
        if (!found)
            return;
        const CSalGitStash* st = &stash;
        std::wstring name = GcW(st->Ref + "  " + st->Message);
        if (!GcAsk(this, GcFormatStr(IDS_Q_DROPSTASH, name.c_str()), IDS_BTN_DELETE, 2, true))
            return;
        CGcJob job;
        job.OpId = IDS_OP_STASHDROP;
        job.Op = "stash-drop";
        job.Summary = st->Message;
        job.Snapshot = st->Oid;
        job.RefreshHistory = true;
        CGcJobStep s;
        s.Args = {L"stash", L"drop", GcW(st->Ref)};
        s.VerifyRef = st->Ref;
        s.VerifyOid = st->Oid;
        job.Steps.push_back(s);
        GcRunJob(this, job);
        return;
    }
    case CM_RENAMEBRANCH:
    {
        if (CtxRef.compare(0, 11, "refs/heads/") != 0)
            return;
        std::string old = CtxRef.substr(11), name;
        if (!GcNameDialog(this, IDS_OP_RENAMEBRANCH, IDS_L_NEWNAME, old, &name) || name == old)
            return;
        GcSimpleJob(this, IDS_OP_RENAMEBRANCH, {L"branch", L"-m", L"--end-of-options", GcW(old), GcW(name)}, gccWrite, std::string(), true);
        return;
    }
    case CM_DELETEBRANCH:
    {
        if (CtxRef.compare(0, 11, "refs/heads/") != 0)
            return;
        std::string name = CtxRef.substr(11);
        if (name == repo->HeadBranch)
            return;
        if (!GcAsk(this, GcFormatStr(IDS_Q_DELETEBRANCH, GcW(name).c_str()), IDS_BTN_DELETE, 2, true))
            return;
        CGcJob job;
        job.OpId = IDS_OP_DELETEBRANCH;
        job.Op = "branch-delete";
        job.RefreshHistory = true;
        CGcJobStep s;
        s.Args = {L"branch", L"-d", L"--end-of-options", GcW(name)};
        job.Steps.push_back(s);
        int tid = repo->Id;
        job.After = [this, name, tid](const CGcResult& r)
        {
            if (r.Ok() || r.Err.find("not fully merged") == std::string::npos)
                return false;
            CGcTabRepo* rp = TabById(tid);
            if (rp == nullptr)
                return true;
            // 455 P7: the count of the commits only the branch has is read on a worker (a slow Git
            // never stops the window); 455 T1: the question shows the branch's tab, its job runs there
            CGcRepoCtx ctx = rp->Ctx();
            auto only = std::make_shared<int>(0);
            GcAsyncSay(
                HWindow,
                [ctx, name, only]()
                {
                    CGcResult c = GcRun(ctx.Make({L"rev-list", L"--count", GcW("refs/heads/" + name), L"^HEAD", L"--"}));
                    *only = c.Ok() ? atoi(SalGitTrimEol(c.Out).c_str()) : 0;
                },
                [this, name, tid, only]()
                {
                    // 455 T1 (review round 2): asked once no other question is open
                    WhenNoModal([this, name, tid, only]()
                                {
                    if (ActivateTabById(tid, true) == nullptr)
                        return;
                    if (!GcAsk(this, GcFormatStr(IDS_Q_DELETEUNMERGED, *only, GcW(name).c_str()), IDS_BTN_FORCEDELETE, 2, true))
                        return;
                    CGcJob j2;
                    j2.TabId = tid;
                    j2.OpId = IDS_OP_DELETEBRANCH;
                    j2.Op = "branch-delete";
                    j2.RefreshHistory = true;
                    CGcJobStep s2;
                    s2.Args = {L"branch", L"-D", L"--end-of-options", GcW(name)};
                    j2.Steps.push_back(s2);
                    GcRunJob(this, j2); });
                },
                [this](const std::wstring& t)
                { ShowError(IDS_OP_DELETEBRANCH, t); });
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
        form.DefaultIndex = 1; // the remote deletion cannot be undone (FR-095)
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
        s.Args = {L"tag", L"-d", L"--end-of-options", GcW(name)};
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
        if (remote.empty())
            return;
        // 455 G7: the branch on the remote is the one the remote's fetch refspecs map to this
        // remote-tracking ref ("+refs/heads/team/*:refs/remotes/origin/*" - not "refs/heads/<rest>");
        // none, or more than one: nothing is deleted
        std::string remoteRef;
        {
            CGcResult fr = GcRunPumped(repo->Ctx().Make({L"config", L"--get-all", L"--end-of-options", GcW("remote." + remote + ".fetch")})); // 455 P7
            std::vector<std::string> specs;
            for (const std::string& l : SalGitLines(fr.Out))
                if (!l.empty())
                    specs.push_back(l);
            if (!SalGitRemoteBranchFromTracking(CtxRef, specs, &remoteRef) || remoteRef.compare(0, 11, "refs/heads/") != 0)
            {
                ShowInfo(GcFormatStr(IDS_E_REMOTEREFSPEC, GcW(rest).c_str()));
                return;
            }
        }
        branch = remoteRef.substr(11);
        if (GcProtectedRefused(this, repo, branch))
            return;
        if (!GcAsk(this, GcFormatStr(IDS_Q_DELETEREMOTEBRANCH, GcW(branch).c_str(), GcW(remote).c_str()), IDS_BTN_DELETE, 2, true))
            return;
        GcSimpleJob(this, IDS_OP_DELETEBRANCH, {L"push", L"--progress", L"--end-of-options", GcW(remote), GcW(":" + remoteRef)},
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
        if (mode < 0 || !GcPushedRewriteOk(this, repo, oid, IDS_BTN_RESET))
            return;

        // 455 P7: the files a hard reset throws away and the commits it leaves are read on a worker
        // (a slow Git never stops the window); the question and the job then belong to the tab
        struct CResetInfo
        {
            std::vector<std::string> Lost;
            int Leaving = 0;
        };
        auto info = std::make_shared<CResetInfo>();
        CGcRepoCtx ctx = repo->Ctx();
        int tid = repo->Id;
        GcAsyncSay(
            HWindow,
            [ctx, oid, mode, info]()
            {
                if (mode == 3)
                    info->Lost = GcPathsLostByReset(ctx, oid);
                CGcResult lv = GcRun(ctx.Make({L"rev-list", L"--count", L"HEAD", L"^" + GcW(oid)}));
                info->Leaving = lv.Ok() ? atoi(SalGitTrimEol(lv.Out).c_str()) : 0;
            },
            [this, oid, mode, info, tid]()
            {
                // 455 T1 (review round 2): asked once no other question is open
                WhenNoModal([this, oid, mode, info, tid]()
                            {
                static const WCHAR* modes[] = {L"--soft", L"--mixed", L"--keep", L"--hard"};
                static const char* modeNames[] = {"soft", "mixed", "keep", "hard"};
                if (ActivateTabById(tid, true) == nullptr)
                    return;
                std::wstring text;
                if (!info->Lost.empty())
                {
                    std::wstring list;
                    for (size_t i = 0; i < info->Lost.size() && i < 10; i++)
                        list += L"  " + GcW(info->Lost[i]) + L"\n";
                    if (info->Lost.size() > 10)
                        list += L"  ...\n";
                    text = GcFormatStr(IDS_Q_RESETFILES, (int)info->Lost.size(), list.c_str());
                }
                if (info->Leaving > 0)
                    text += (text.empty() ? L"" : L"\n") + GcFormatStr(IDS_Q_RESETLEAVE, info->Leaving);
                if (!text.empty() && !GcAsk(this, text, IDS_BTN_RESET, 2, true))
                    return;
                CGcJob job;
                job.TabId = tid;
                job.OpId = IDS_OP_RESET;
                job.Op = "reset";
                job.Summary = std::string(modeNames[mode]) + " " + oid.substr(0, 12);
                job.RefreshHistory = true;
                if (mode == 3)
                    job.SnapshotPathsFn = [oid](const CGcRepoCtx& c)
                    { return GcPathsLostByReset(c, oid); };
                CGcJobStep s;
                // 455 D1/D2 (review): a submodule's own changes are never thrown away by the
                // parent's reset, also with submodule.recurse=true (the snapshot leaves them out)
                s.Args = {L"reset", L"--no-recurse-submodules", modes[mode], GcW(oid)};
                job.Steps.push_back(s);
                GcRunJob(this, job); });
            },
            [this](const std::wstring& t)
            { ShowError(IDS_OP_RESET, t); });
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
        if (!GcAsk(this, GcFormatStr(IDS_Q_CHERRYPICK, (int)oids.size(), b.c_str()), IDS_BTN_CHERRYPICK))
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
        const CSalGitLogRecord* c = GcCommitOf(repo, oid);
        int mainline = 0;
        if (c != nullptr && c->Parents.size() > 1)
        {
            CGcForm form;
            form.Title = GcStr(IDS_OP_REVERT);
            form.WidthDip = 520;
            form.AddText(GcFormatStr(IDS_Q_REVERTMERGE, GcW(oid.substr(0, 7)).c_str()));
            std::vector<std::wstring> items;
            for (size_t i = 0; i < c->Parents.size(); i++)
            {
                const CSalGitLogRecord* p = GcCommitOf(repo, c->Parents[i]);
                items.push_back(std::to_wstring(i + 1) + L"   " + GcW(c->Parents[i].substr(0, 7)) +
                                (p != nullptr ? L"   " + GcW(p->Subject) : std::wstring()));
            }
            int combo = form.AddCombo(GcStr(IDS_L_MAINLINE), items, 0);
            form.OkCancel(GcStr(IDS_BTN_REVERT));
            if (form.Show(HWindow) != IDOK)
                return;
            mainline = form.Sel(combo) + 1;
            if (mainline < 1)
                return;
        }
        else if (!GcAsk(this, GcFormatStr(IDS_Q_REVERT, GcW(oid.substr(0, 7)).c_str(), GcW(c != nullptr ? c->Subject : std::string()).c_str()),
                        IDS_BTN_REVERT))
            return;
        CGcJob job;
        job.OpId = IDS_OP_REVERT;
        job.Op = "revert";
        job.RefreshHistory = true;
        CGcJobStep s;
        s.Args = {L"revert", L"--no-edit"};
        if (mainline > 0)
        {
            s.Args.push_back(L"-m");
            s.Args.push_back(std::to_wstring(mainline));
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
            for (const CGcFileItem& f : files)
                if (!SalGitLfsNameOk(f.Path))
                {
                    ShowInfo(GcStr(IDS_E_LFSDASH)); // 455 S6: it would be read as an option
                    return;
                }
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
            if (!GetFileAttributesExW(GcExact(AbsPath(f.Path)).c_str(), GetFileExInfoStandard, &fa) || (fa.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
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
                    if (!SalGitLfsNameOk(f.Path))
                    {
                        ShowInfo(GcStr(IDS_E_LFSDASH)); // 455 S6
                        return;
                    }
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
            job.Steps.push_back(GcPathStep({L"restore", L"--no-recurse-submodules", L"--staged"}, GcPathsOf(files, true)));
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
            s.Args = {L"reset", L"-q", L"--", L"."}; // 455 D5: paths only - `reset -q` ends a merge (MERGE_HEAD)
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
        std::vector<CGcFileItem> tracked, untracked, submodules;
        for (const CGcFileItem& f : files)
        {
            if (f.Conflict)
                continue;
            if (f.Submodule)
            {
                // 455 D1: a submodule's changes are its own repository's (with submodule.recurse a
                // restore threw away its uncommitted work); left out, the message names them
                submodules.push_back(f);
                continue;
            }
            // 455 D7: an intent-to-add file (`git add -N`, work status 'A') is new: it goes to the
            // Recycle Bin and out of the index - a restore from the index emptied it
            if (f.Status == '?' || f.Status == '!' || f.Status == 'A')
                untracked.push_back(f);
            else
                tracked.push_back(f);
        }
        if (!submodules.empty())
            ShowInfo(GcFormatStr(IDS_I_SUBMODULESKIPPED, GcNameList(submodules).c_str()));
        if (tracked.empty() && untracked.empty())
            return;
        std::wstring text;
        if (!tracked.empty())
            text = GcFormatStr(IDS_Q_DISCARD, (int)tracked.size(), GcNameList(tracked).c_str());
        if (!untracked.empty())
            text += (text.empty() ? L"" : L"\n") + GcFormatStr(IDS_Q_DISCARDUNTRACKED, (int)untracked.size(), GcNameList(untracked).c_str());
        if (!GcAsk(this, text, IDS_BTN_DISCARD, 2, true))
            return;
        std::vector<std::wstring> recycle;
        for (const CGcFileItem& f : untracked)
        {
            std::wstring a = AbsPath(f.Path);
            if (!a.empty()) // ("" = not a name inside the work tree, D-F6)
                recycle.push_back(a);
        }
        std::vector<std::string> addedInIndex;
        for (const CGcFileItem& f : untracked)
            if (f.Status == 'A')
                addedInIndex.push_back(f.Path);
        CGcJob job;
        job.OpId = IDS_OP_DISCARD;
        job.Op = "discard";
        job.Summary = std::to_string(files.size()) + " files";
        job.SnapshotPaths = GcPathsOf(tracked);
        // review round 4 (B-F2): the files new in the index leave it first - `rm --cached` refuses a
        // staged new file edited since ("staged content different from both the file and the HEAD");
        // after the restore of the tracked files that refusal failed the job with their changes
        // already thrown away and no Undo (a failed job is not journaled as undoable)
        if (!addedInIndex.empty())
            job.Steps.push_back(GcPathStep({L"rm", L"--cached", L"-r", L"--quiet"}, addedInIndex));
        if (fromStaged)
        {
            // restoring a staged rename from HEAD writes its source too: a file the user made
            // there since goes into the snapshot first (a path that does not exist is skipped)
            for (const CGcFileItem& f : tracked)
                if (!f.OrigPath.empty())
                    job.SnapshotPaths.push_back(f.OrigPath);
        }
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
                job.Steps.push_back(GcPathStep({L"restore", L"--no-recurse-submodules", L"--source=HEAD", L"--staged", L"--worktree"}, inHead));
            }
            else
                job.Steps.push_back(GcPathStep({L"restore", L"--no-recurse-submodules", L"--worktree"}, GcPathsOf(tracked)));
        }
        if (job.Steps.empty())
            job.Op.clear(); // only untracked files: the Recycle Bin is their undo
        job.After = [this, recycle](const CGcResult& r)
        {
            if (!r.Ok())
                return false;
            // 545: a name Windows reads as another one never goes to the shell (it would recycle the other
            // file): it is deleted exactly, after the question about a permanent delete, whatever the bin says
            std::vector<std::wstring> bin, permanent;
            for (const std::wstring& p : recycle)
                (SalPathWin32AltersW(p.c_str()) ? permanent : bin).push_back(p);
            std::wstring err;
            if (!GcRecycle(bin, &err))
                for (const std::wstring& p : bin)
                    if (GcPathExists(p)) // (the shell may have taken some of them)
                        permanent.push_back(p);
            if (!permanent.empty() && GcAsk(this, GcFormatStr(IDS_Q_PERMANENT, GcPathList(permanent).c_str()), IDS_BTN_PERMANENT, 2, true))
            {
                std::wstring kept;
                int n = 0;
                for (const std::wstring& p : permanent)
                {
                    std::wstring at;
                    DWORD e = GcDeleteTree(p, &at);
                    if (e != 0 && ++n <= 10)
                        kept += at + L": " + GcWinErrorText(e) + L"\n";
                }
                if (n > 10)
                    kept += L"...\n";
                if (n > 0)
                    ShowError(IDS_OP_DISCARD, GcFormatStr(IDS_E_NOTDELETED, kept.c_str()));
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
        std::vector<CGcFileItem> files, submodules;
        for (const CGcFileItem& f : UnstagedList.Selected())
            if (f.Submodule)
                submodules.push_back(f);
            else if (f.Status != '?' && f.Status != '!')
                files.push_back(f);
        if (!submodules.empty())
        {
            // 455 D2: `git rm -r -f` of a submodule deletes its work tree with what is not committed
            ShowInfo(GcFormatStr(IDS_E_REMOVESUBMODULE, GcNameList(submodules).c_str()));
            return;
        }
        if (files.empty())
        {
            OnCommand(CM_DISCARD, NULL, 0); // untracked: Remove = to the Recycle Bin
            return;
        }
        if (!GcAsk(this, GcFormatStr(IDS_Q_REMOVE, (int)files.size(), GcNameList(files).c_str()), IDS_BTN_REMOVE, 2, true))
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
        if (!GcAsk(this, GcFormatStr(IDS_Q_STOPTRACKING, (int)files.size()), IDS_BTN_STOPTRACK))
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
            CreateDirectoryW(GcExact((repo->Paths.CommonDir.empty() ? repo->Paths.GitDir : repo->Paths.CommonDir) + L"\\info").c_str(), NULL);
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
            BOOL ok = !p.empty() && (id == CM_VIEWFILE ? SalamanderGeneral->ViewFileW(p.c_str()) : SalamanderGeneral->EditFileW(p.c_str()));
            if (!ok)
                ShowInfo(GcFormatStr(IDS_E_NOFILE, p.empty() ? GcW(f.Path).c_str() : p.c_str()));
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
        GcAsyncSay(
            HWindow, [ctx, rev, path, tag, out]()
            { *out = GcExtractTemp(ctx, rev, path, tag); },
            [this, out, path]()
            {
                if (out->empty() || !SalamanderGeneral->ViewFileW(out->c_str()))
                    ShowInfo(GcFormatStr(IDS_E_NOFILE, GcW(path).c_str()));
            },
            [this](const std::wstring& t)
            { ShowInfo(t); });
        return;
    }
    case CM_COPYPATH:
    case CM_COPYFILES:
    {
        int kind;
        std::wstring t;
        for (const CGcFileItem& f : CurrentFiles(&kind))
        {
            std::wstring one = id == CM_COPYPATH ? AbsPath(f.Path) : GcW(f.Path);
            if (!one.empty()) // ("" = not a name inside the work tree, D-F6)
                t += one + L"\r\n";
        }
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
                s.Args = {L"commit", L"--no-edit", L"--cleanup=strip"}; // 455 G5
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
                    SetCommitText(L"");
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
        if (id == CM_ABORT && !GcAsk(this, GcStr(IDS_Q_ABORT), IDS_B_ABORT, 2, true))
            return;
        if (id == CM_SKIP && !GcAsk(this, GcStr(IDS_Q_SKIP), IDS_B_SKIP, 2, true))
            return;
        CGcJob job;
        job.OpId = id == CM_ABORT ? IDS_OP_ABORT : IDS_OP_CONTINUE;
        job.RefreshHistory = true;
        // hand-made conflict resolutions and other changes: a snapshot first (refs/tandem/safety)
        job.SnapshotPathsFn = [](const CGcRepoCtx& c)
        { return GcPathsLostByReset(c, std::string()); };
        CGcJobStep s;
        // 455 D1/D2 (review round 2): an abort or skip resets the work tree - never a submodule's
        // own changes, also with submodule.recurse=true (the snapshot leaves submodules out)
        s.Args = {L"-c", L"submodule.recurse=false", what, id == CM_ABORT ? L"--abort" : L"--skip"};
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
        if (!GcAsk(this, GcFormatStr(mine ? IDS_Q_USEMINE : IDS_Q_USETHEIRS, (int)files.size()), mine ? IDS_BTN_USEMINE : IDS_BTN_USETHEIRS, 2, true))
            return;
        // during a rebase "ours" is the branch being rebased onto: mine = theirs
        bool ours = repo->State.Rebase ? !mine : mine;
        CGcJob job;
        job.OpId = IDS_OP_RESOLVE;
        job.Op = "resolve";
        job.SnapshotPaths = GcPathsOf(files);
        job.Steps.push_back(GcPathStep({L"checkout", L"--no-recurse-submodules", ours ? L"--ours" : L"--theirs"}, GcPathsOf(files)));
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
        job.Steps.push_back(GcPathStep({L"checkout", L"--no-recurse-submodules", L"-m"}, GcPathsOf(files)));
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
        // 455 P1: a merge tool that runs in a console (vimdiff - also Git's own guess when none is
        // configured) waits for keys nobody can type: refused before it starts (read on the
        // worker); any other tool's step can be cancelled
        s.Cancellable = true;
        std::string noTool = GcU8(GcStr(IDS_E_NOMERGETOOL));
        auto refused = std::make_shared<std::string>(); // set on the worker, read by After
        s.Prepare = [noTool, refused](const CGcRepoCtx& ctx, std::vector<std::wstring>*, std::string* error)
        {
            CGcResult t = GcRun(ctx.Make({L"config", L"--get", L"merge.tool"}));
            std::string tool = SalGitTrimEol(t.Out);
            if (tool.empty())
            {
                *error = noTool;
                return false;
            }
            if (SalGitTerminalMergeTool(tool))
            {
                *error = GcU8(GcFormatStr(IDS_E_MERGETOOLTERMINAL, GcW(tool).c_str()));
                *refused = *error;
                return false;
            }
            return true;
        };
        job.Steps.push_back(s);
        job.After = [this, noTool, refused](const CGcResult& r)
        {
            if (r.Ok())
                return false;
            if (!refused->empty())
            {
                ShowInfo(GcW(*refused)); // the refusal of the step's Prepare (IDS_E_MERGETOOLTERMINAL)
                return true;
            }
            if (r.Err == noTool || r.Err.find("merge.tool") != std::string::npos || r.Out.find("merge.tool") != std::string::npos)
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
        GcAsyncSay(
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
            },
            [this](const std::wstring& t)
            { ShowInfo(t); });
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
        GcSimpleJob(this, IDS_OP_LFS, {L"lfs", L"fetch"}, gccNetwork, std::string(), false, IDS_M_LFS_FETCH);
        return;
    case CM_LFS_PULL:
    {
        // "git lfs pull" is "git lfs fetch" + "git lfs checkout" (Git LFS's own definition): the
        // download may be cancelled, the checkout writes the working tree and is never killed
        // (review 451 N6: Cancel ended the pull inside its checkout)
        CGcJob job;
        job.OpId = IDS_OP_LFS;
        job.Name = GcNoMnemonic(GcStr(IDS_M_LFS_PULL));
        while (!job.Name.empty() && job.Name.back() == L'.')
            job.Name.pop_back();
        job.Class = gccNetwork;
        CGcJobStep fetch, checkout;
        fetch.Args = {L"lfs", L"fetch"};
        checkout.Args = {L"lfs", L"checkout"};
        checkout.Title = GcStr(IDS_PW_ST_LFSCHECKOUT);
        job.Steps.push_back(fetch);
        job.Steps.push_back(checkout);
        GcRunJob(this, job);
        return;
    }
    case CM_LFS_CHECKOUT:
        GcSimpleJob(this, IDS_OP_LFS, {L"lfs", L"checkout"}, gccWrite, std::string(), false, IDS_M_LFS_CHECKOUT);
        return;
    case CM_LFS_PRUNE:
        if (GcAsk(this, GcStr(IDS_Q_LFSPRUNE), IDS_BTN_DELETE, 2, true))
            GcSimpleJob(this, IDS_OP_LFS, {L"lfs", L"prune"}, gccNetwork, std::string(), false, IDS_M_LFS_PRUNE);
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
        std::wstring home = GcExpandEnv(L"%USERPROFILE%\\.gitconfig");
        if (GcAsk(this, GcFormatStr(IDS_Q_LFSINSTALLUSER, home.c_str()), IDS_BTN_ENABLE))
            GcSimpleJob(this, IDS_OP_LFS, {L"lfs", L"install"});
        return;
    }
    }
}
