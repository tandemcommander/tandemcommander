// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcdialogs.cpp - the Git window's dialogs (gcdialogs.h).

#include "precomp.h"
#include "gcframe.h"
#include "gccmds.h"
#include "gcops.h"
#include "gcdialogs.h"
#include "gcform.h"
#include "gcwatch.h"
#include "gcsignin.h"

// ---------------------------------------------------------------------------
// helpers

bool GcValidRefName(const std::string& n)
{
    if (n.empty() || n == "@" || n == "HEAD" || n[0] == '-' || n[0] == '/' || n.back() == '/' || n.back() == '.')
        return false;
    if (n.find("..") != std::string::npos || n.find("@{") != std::string::npos || n.find("//") != std::string::npos)
        return false;
    if (n.size() >= 5 && n.compare(n.size() - 5, 5, ".lock") == 0)
        return false;
    for (size_t i = 0; i < n.size(); i++)
    {
        unsigned char c = (unsigned char)n[i];
        if (c < 0x20 || c == 0x7F || c == ' ' || c == '~' || c == '^' || c == ':' || c == '?' || c == '*' || c == '[' || c == '\\')
            return false;
        // a component never starts with '.' nor ends with ".lock"
        if (c == '.' && (i == 0 || n[i - 1] == '/'))
            return false;
        if (c == '/' && i >= 5 && n.compare(i - 5, 5, ".lock") == 0)
            return false;
    }
    return true;
}

static std::wstring GcGlobalConfigFile()
{
    return GcExpandEnv(L"%USERPROFILE%\\.gitconfig");
}

static std::wstring GcForwardSlashes(std::wstring p)
{
    for (auto& c : p)
        if (c == L'\\')
            c = L'/';
    return p;
}

// a Git command outside a repository tab (clone, init, global config): synchronous and short, or
// on a worker
static CGcResult GcRunPlain(std::vector<std::wstring> args, const std::wstring& dir, CGcClass cls = gccWrite)
{
    CGcRun r;
    r.Args = args;
    r.Dir = dir;
    r.Class = cls;
    return GcRun(r);
}

// 458 review round 3 (C / D): the Git detection asked on a window's thread (Options, Detect Again, the
// "Git was not found" box). A Git window's thread waits pumped (455 P7: the window answers);
// Tandem Commander's main thread (Options from its menu) waits for a worker without dispatching
// anything (rules 143 / 421) - either way within GcRunVersion's limit
static CGcGitInfo GcDetectGitFromWindow(bool force)
{
    auto g = std::make_shared<CGcGitInfo>();
    auto work = [g, force]()
    { *g = GcDetectGit(force); };
    HWND main = SalamanderGeneral != NULL ? SalamanderGeneral->GetMainWindowHWND() : NULL;
    if (main == NULL || GetWindowThreadProcessId(main, NULL) != GetCurrentThreadId())
    {
        GcPumped(work);
        return *g;
    }
    try
    {
        std::thread t(work);
        t.join();
    }
    catch (...)
    {
        work(); // (no thread: here, the limit still holds)
    }
    return *g;
}

// a Git that cannot be used, in words: not found, too old, did not answer
static std::wstring GcGitUnusableText(const CGcGitInfo& g)
{
    if (g.State == ggsOffPath)
        return GcFormatStr(IDS_E_GITOFFPATH, g.OffPathInstall.c_str());
    if (g.State == ggsTooOld)
        return GcFormatStr(IDS_E_GITTOOOLD, GcW(g.Version.Text).c_str());
    if (g.NoAnswer) // (review round 3, D: "Git was not found" was not true)
        return GcFormatStr(IDS_SI_E_NOANSWER, 10);
    return GcStr(IDS_E_NOGIT);
}

static std::vector<std::wstring> GcRefNames(CGcTabRepo* repo, int kinds, std::vector<std::string>* full)
{
    std::vector<std::wstring> names;
    for (const CSalGitRef& r : repo->Refs)
    {
        bool ok = ((kinds & 1) && r.Kind == sgrkLocal) || ((kinds & 2) && r.Kind == sgrkRemote && !SalGitIsRemoteHeadRef(r)) ||
                  ((kinds & 4) && r.Kind == sgrkTag);
        if (!ok)
            continue;
        names.push_back(GcW(r.Name));
        if (full != nullptr)
            full->push_back(r.FullName);
    }
    return names;
}

// ---------------------------------------------------------------------------
// opening a repository

bool GcNoGitDialog(CGcFrame* f, const CGcGitInfo& gIn)
{
    CGcGitInfo g = gIn;
    auto textOf = [](const CGcGitInfo& g)
    { return GcGitUnusableText(g); };
    for (;;)
    {
        CGcForm form;
        form.Title = GcStr(IDS_PLUGINNAME);
        form.IconKind = 2;
        form.WidthDip = 460;
        form.AddText(textOf(g));
        form.AddButton(IDOK, GcStr(IDS_BTN_DETECT));
        form.AddButton(IDCANCEL, GcStr(IDS_P_CLOSE));
        if (form.Show(f->HWindow) != IDOK)
            return false;
        g = GcDetectGitFromWindow(true); // (458 review round 3, D: the window answers meanwhile)
        f->UpdateStatusBar();
        if (g.State == ggsOk)
            return true;
    }
}

int GcOwnershipDialog(CGcFrame* f, const std::wstring& folder, std::wstring* safeDir, std::wstring* topOut)
{
    // the top level Git would accept: discovered once with this folder allowed (a read) - on a
    // worker while the window answers (455 P7)
    auto top = std::make_shared<std::wstring>(folder);
    GcPumped([folder, top]()
             {
        CGcRepoPaths p;
        std::wstring msg;
        CGcCommandLog log;
        if (GcDiscover(folder, GcForwardSlashes(folder), &p, &msg, &log) == gdrOk)
            *top = p.TopLevel;
        else if (GcDiscover(folder, L"*", &p, &msg, &log) == gdrOk)
            *top = p.TopLevel; });
    *topOut = *top;
    std::wstring value = GcForwardSlashes(*top);
    CGcForm form;
    form.Title = GcStr(IDS_PLUGINNAME);
    form.IconKind = 2;
    form.WidthDip = 500;
    form.AddText(GcFormatStr(IDS_E_OWNERSHIP, top->c_str(), GcGlobalConfigFile().c_str()));
    form.AddButton(1, GcStr(IDS_BTN_TRUST));
    form.AddButton(100, GcStr(IDS_BTN_THISTIME)); // (never 2: that is IDCANCEL)
    form.AddButton(IDCANCEL, GcStr(IDS_BTN_CANCEL));
    form.Validate = [&](CGcForm& fm, int b)
    {
        if (b != 1)
            return true;
        // 455 H2: an entry the global configuration holds already is not added again
        // (455 P7, review round 2: both Git runs on a worker while the window answers)
        auto have = std::make_shared<CGcResult>();
        GcPumped([have]()
                 { *have = GcRunPlain({L"config", L"--global", L"--get-all", L"safe.directory"}, std::wstring(), gccRead); });
        std::vector<std::string> values;
        for (const std::string& l : SalGitLines(have->Out))
            if (!l.empty())
                values.push_back(l);
        if (SalGitHasPathValue(values, GcU8(value)))
            return true;
        auto r = std::make_shared<CGcResult>();
        GcPumped([r, value]()
                 { *r = GcRunPlain({L"config", L"--global", L"--add", L"safe.directory", value}, std::wstring()); });
        if (!r->Ok())
        {
            fm.Error(GcFormatStr(IDS_E_OPFAILED, GcStr(IDS_OP_CONFIG).c_str(), r->Message().c_str()));
            return false;
        }
        return true;
    };
    int b = form.Show(f->HWindow);
    *safeDir = value;
    return b == 1 ? 1 : b == 100 ? 2
                                 : 0;
}

void GcOpenWithSafeDir(CGcFrame* f, const std::wstring& folder, const std::wstring& safeDir, unsigned pageSerial)
{
    struct CRes
    {
        CGcDiscoverResult Res = gdrError;
        CGcRepoPaths Paths;
        std::wstring Message;
        std::vector<CSalGitTrustFinding> Findings;
    };
    auto res = std::make_shared<CRes>();
    f->Progress(IDS_OP_REFRESH, std::wstring(), -1);
    DWORD ae = GcAsync(
        f->HWindow,
        [res, folder, safeDir]()
        {
            CGcCommandLog log;
            res->Res = GcDiscover(folder, safeDir, &res->Paths, &res->Message, &log);
            if (res->Res == gdrOk)
            {
                CGcRepoCtx ctx;
                ctx.Top = res->Paths.TopLevel;
                ctx.SafeDir = safeDir;
                ctx.Log = &log;
                res->Findings = GcTrustScan(ctx, res->Paths);
            }
        },
        [f, res, folder, safeDir, pageSerial]()
        {
            f->EndProgress();
            // 455 (review round 2, MUST-1): the new tab becomes the active one only when no question
            // or box of the window is open - a command waiting in its question acts on its own tab
            f->WhenNoModal([f, res, folder, safeDir, pageSerial]()
                           {
                if (res->Res != gdrOk)
                {
                    f->ShowError(IDS_OP_REFRESH, GcFormatStr(IDS_E_DISCOVER, folder.c_str(), res->Message.c_str()));
                    return;
                }
                GcAddRepoTab(f, res->Paths, safeDir, res->Findings, true, pageSerial); });
        });
    if (ae != 0) // (458 review round 1, V1-4: no worker - the progress ends with the reason)
        f->ShowError(IDS_OP_REFRESH, GcFormatStr(IDS_E_DISCOVER, folder.c_str(), GcAsyncFailText(ae).c_str()));
}

static std::wstring GcFindingTextAt(const CSalGitTrustFinding& fd);

// 455 S1: a finding of a submodule names the submodule; the scan's own markers say what it could
// not look at (fail closed: they are findings too)
std::wstring GcFindingText(const CSalGitTrustFinding& fd)
{
    if (fd.Key == SALGIT_SCAN_REPARSE)
        return GcFormatStr(IDS_TR_REPARSE, GcW(fd.Value).c_str());
    if (fd.Key == SALGIT_SCAN_INCOMPLETE)
        return GcStr(IDS_TR_INCOMPLETE);
    if (fd.Key == SALGIT_SCAN_UNRESOLVED)
        return GcFormatStr(IDS_TR_UNRESOLVED, GcW(fd.Where.empty() ? fd.Value : fd.Where).c_str());
    std::wstring t = GcFindingTextAt(fd);
    if (!fd.Where.empty())
        t = GcFormatStr(IDS_TR_INSUBMODULE, GcW(fd.Where).c_str(), t.c_str());
    return t;
}

static std::wstring GcFindingTextAt(const CSalGitTrustFinding& fd)
{
    std::string k = SalGitLower(fd.Key);
    std::wstring v = GcW(fd.Value);
    if (k.compare(0, 5, "hook:") == 0)
        return GcFormatStr(IDS_TR_HOOK, GcW(fd.Key.substr(5)).c_str());
    if (k == "core.fsmonitor")
        return GcFormatStr(IDS_TR_FSMONITOR, v.c_str());
    if (k == "core.hookspath")
        return GcFormatStr(IDS_TR_HOOKSPATH, v.c_str());
    if (k.compare(0, 7, "filter.") == 0)
        return GcFormatStr(IDS_TR_FILTER, v.c_str());
    if (k.compare(0, 5, "diff.") == 0 || k.compare(0, 6, "merge.") == 0 || k.compare(0, 10, "mergetool.") == 0 ||
        k.compare(0, 9, "difftool.") == 0)
        return GcFormatStr(IDS_TR_DIFFEXT, v.c_str());
    if (k == "core.sshcommand")
        return GcFormatStr(IDS_TR_SSHCOMMAND, v.c_str());
    if (k == "core.editor" || k == "core.pager" || k == "sequence.editor" || k.compare(0, 6, "pager.") == 0)
        return GcFormatStr(IDS_TR_EDITOR, v.c_str());
    if (k.compare(0, 8, "include.") == 0 || k.compare(0, 10, "includeif.") == 0)
        return GcFormatStr(IDS_TR_INCLUDE, v.c_str());
    if (k.compare(0, 11, "credential.") == 0)
        return GcFormatStr(IDS_TR_CREDENTIAL, v.c_str());
    if (SalGitIsTransportKey(k)) // 457 (security round 1, F1)
        return GcFormatStr(IDS_TR_TRANSPORT, (GcW(fd.Key) + L" = " + v).c_str());
    return GcFormatStr(IDS_TR_OTHER, (GcW(fd.Key) + L" = " + v).c_str());
}

// 452: the full form of a folder typed in any form ("c:/a", "a\b", "C:") - unchanged if refused
static std::wstring GcFullFolder(const std::wstring& path)
{
    if (SalPathWin32AltersW(path.c_str())) // 545: the full form would be another folder's
        return path;
    // plain path: such a name was left as it is above
    DWORD n = GetFullPathNameW(path.c_str(), 0, NULL, NULL);
    if (n == 0)
        return path;
    std::wstring full(n, L'\0');
    // plain path: such a name was left as it is above
    DWORD got = GetFullPathNameW(path.c_str(), n, &full[0], NULL);
    if (got == 0 || got >= n)
        return path;
    full.resize(got);
    return full;
}

// 452: 'path' is the folder 'dir' or lies inside it - both in their full form, compared whole
// component by component with the file system's rule (never a byte prefix: a case fold may change
// a name's byte length)
static bool GcFolderIsWithin(std::wstring path, std::wstring dir)
{
    path = GcFullFolder(path);
    dir = GcFullFolder(dir);
    auto trim = [](std::wstring& s)
    {
        while (s.size() > 1 && s.back() == L'\\')
            s.pop_back();
    };
    trim(path);
    trim(dir);
    std::string d = GcU8(dir);
    if (d.empty())
        return false;
    while (!path.empty())
    {
        std::string p = GcU8(path);
        if (SalNameOrderEqualCI(p.c_str(), (int)p.size(), d.c_str(), (int)d.size()))
            return true;
        size_t s = path.find_last_of(L'\\');
        if (s == std::wstring::npos)
            break;
        path.resize(s);
        trim(path);
    }
    return false;
}

// 452: a repository open already in tab 'open': its tab, and the page it was chosen on closes (a
// tab that is active already is not activated again - that would clear its filters and selection)
static void GcActivateOpenTab(CGcFrame* f, int open, unsigned pageSerial, bool interactive)
{
    CSalGitPlace pl = SalGitPagePlace(open, pageSerial, f->Page.Exists, f->Page.Serial, interactive, true, (int)f->Tabs.size(),
                                      !f->Page.Folder.empty());
    if (pl == sgplNone)
        return;
    if (pl == sgplActivateOpenClosePage)
        f->DropPage();
    if (open != f->Active)
        f->ActivateTab(open);
    else
        f->UpdateTabs();
}

void GcAddRepoTab(CGcFrame* f, const CGcRepoPaths& paths, const std::wstring& safeDir, const std::vector<CSalGitTrustFinding>& findings,
                  bool interactive, unsigned pageSerial)
{
    int open = f->TabOfRepo(paths.Identity, paths.TopLevel);
    if (open >= 0)
    {
        GcActivateOpenTab(f, open, pageSerial, interactive);
        return;
    }
    CGcRepoSettings s = GcRepoSettingsGet(paths.Identity, paths.TopLevel);
    bool untrusted = false;
    if (!findings.empty())
    {
        DWORD hash = SalGitTrustHash(findings);
        if (s.Trust != hash)
        {
            if (!interactive)
                untrusted = true;
            else
            {
                CGcForm form;
                form.Title = GcStr(IDS_G_TRUST_TITLE);
                form.IconKind = 2;
                form.WidthDip = 540;
                form.AddText(GcFormatStr(IDS_G_TRUST_TEXT, paths.TopLevel.c_str()));
                std::vector<std::wstring> items;
                for (const CSalGitTrustFinding& fd : findings)
                    items.push_back(GcFindingText(fd));
                form.AddList(std::wstring(), items, (std::min)(8, (int)items.size() + 1));
                form.AddText(GcStr(IDS_G_TRUST_HINT), GcPal().Text2);
                form.AddButton(IDOK, GcStr(IDS_G_TRUST_SAFE));
                form.AddButton(100, GcStr(IDS_G_TRUST_RUN));
                form.AddButton(IDCANCEL, GcStr(IDS_BTN_CANCEL));
                int b = form.Show(f->HWindow);
                if (b != IDOK && b != 100)
                    return;
                if (b == 100)
                    s.Trust = hash;
                else
                    untrusted = true;
            }
        }
    }
    auto t = std::make_unique<CGcTabRepo>();
    t->Id = f->NextTabId++;
    t->Paths = paths;
    t->Settings = s;
    t->Untrusted = untrusted;
    if (untrusted)
        t->Findings = findings;
    for (const std::string& v : SalGitNeutralizeArgs(findings))
        t->Neutralize.push_back(GcW(v));
    if (untrusted && SalGitFindingsInclude(findings))
    {
        // review round 4 (D-F1): an include may come into force later - scanned again before
        // every job step and refresh (GcTrustRecheck)
        t->Live = std::make_shared<CGcTrustLive>();
        t->Live->Paths = paths;
    }
    t->SafeDir = safeDir;
    t->OwnerWnd = f->HWindow;
    t->View = paths.Bare ? 1 : s.View;
    if (!SalGitSidebarDecode(s.Sidebar, &t->SidebarCollapsed)) // 460: the folds the user left (FR-002)
        t->SidebarCollapsed = SalGitSidebarDefaultCollapsed();
    t->DraftMessage = GcLoadDraft(t.get());
    int id = t->Id;
    GcRepoTouch(s);
    // 452: where it goes - decided now, after the trust question (a modal box: the page may have
    // gone or been replaced meanwhile); the page counts as active (a restore stays behind it)
    int already = f->TabOfRepo(paths.Identity, paths.TopLevel); // (opened while the box was up)
    if (already >= 0)
    {
        GcActivateOpenTab(f, already, pageSerial, interactive);
        return;
    }
    // (459: a page that is the only tab is the window's empty state - any route takes its place)
    CSalGitPlace pl = SalGitPagePlace(-1, pageSerial, f->Page.Exists, f->Page.Serial, interactive, f->Active >= 0 || f->Page.Exists,
                                      (int)f->Tabs.size(), !f->Page.Folder.empty());
    // 462 (FR-009): while the start waits for the tab that was active when the tabs were saved, it
    // alone takes the start page's place; the other restored tabs come quietly
    int rank = f->SessionRankOf(paths.TopLevel); // (the saved list holds top levels - SaveOpenTabs)
    bool wanted = !interactive && !f->WantActive.empty() && rank >= 0 && f->SessionOrder[rank] == f->WantActive;
    pl = SalGitRestorePlace(pl, !interactive, f->WaitingForActive(), wanted, f->WaitingForActive());
    if (wanted)
        f->WantActive.clear(); // (arrived - whatever its place)
    // 462 (FR-006, FR-007): the saved order - a tab of the last session (a restore, or any route
    // while restores are under way) carries its rank and goes to its saved place; any other tab
    // goes to the end; the page is always the last item (PagePos), never a place of its own
    // (review 462 #1: the start's own folder that is a saved tab too keeps its place even when its
    // lookup - a trust question, a big index - ends after every restore)
    bool mentioned = rank >= 0 && f->TakeMentioned(paths.TopLevel);
    if (!interactive || !f->PendingRestores.empty() || mentioned)
        t->Rank = rank;
    std::vector<int> ranks;
    for (auto& x : f->Tabs)
        ranks.push_back(x->Rank);
    int at = SalGitRestoreInsertAt(ranks.data(), (int)ranks.size(), t->Rank);
    if (pl == sgplReplacePage)
        f->DropPage();
    f->Tabs.insert(f->Tabs.begin() + at, std::move(t));
    if (f->Active >= at)
        f->Active++; // (the active tab moved one place right)
    f->SaveOpenTabs();
    GcWatchStart(f->HWindow, id, paths.Bare ? std::wstring() : paths.TopLevel, paths.GitDir);
    // a tab of the last session restored in the background never takes the place of the tab the
    // user opened: the restores end in any order after it (probe 451 ran a fetch in a restored
    // repository instead of the panel's one); it takes the place of a lone page without a folder
    // line (459: the window's empty state)
    if (pl != sgplAppendQuiet)
        f->ActivateTab(at);
    else
        f->UpdateTabs();
    f->FillRecentMenu();
    GcPostMainRequest(gmrSaveConfig, std::wstring());
    // a Git with known security problems: told once per version (FR-004)
    CGcGitInfo g = GcDetectGitCached();
    if (interactive && g.State == ggsOk && g.BelowSecurityFloor())
    {
        std::string key = ";" + g.Version.Text + ";";
        CGcConfig cfg = GcConfigGet();
        if ((";" + cfg.WarnedGitVersions + ";").find(key) == std::string::npos)
        {
            GcConfigChange([&](CGcConfig& c)
                           { c.WarnedGitVersions += (c.WarnedGitVersions.empty() ? "" : ";") + g.Version.Text; });
            f->Box(GcFormatStr(IDS_E_GITFLOOR, GcW(g.Version.Text).c_str()), MB_OK | MB_ICONWARNING);
        }
    }
}

// ---------------------------------------------------------------------------
// Clone, Initialize

static std::string GcNameFromUrl(const std::string& urlIn)
{
    std::string url = urlIn;
    while (!url.empty() && (url.back() == '/' || url.back() == '\\' || url.back() == ' '))
        url.pop_back();
    size_t p = url.find_last_of("/\\:");
    std::string name = p == std::string::npos ? url : url.substr(p + 1);
    if (name.size() > 4 && SalGitLower(name.substr(name.size() - 4)) == ".git")
        name = name.substr(0, name.size() - 4);
    while (!name.empty() && (name.back() == '.' || name.back() == ' '))
        name.pop_back(); // 545: Windows reads such a name as another one
    std::string clean;
    for (char c : name)
        clean += (c == '<' || c == '>' || c == '"' || c == '|' || c == '?' || c == '*') ? '_' : c;
    return clean;
}

static bool GcFolderUsable(const std::wstring& path)
{
    DWORD a = GetFileAttributesW(GcExact(path).c_str());
    if (a == INVALID_FILE_ATTRIBUTES)
        return true;
    if ((a & FILE_ATTRIBUTE_DIRECTORY) == 0)
        return false;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(GcExact(path + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return true;
    bool empty = true;
    do
    {
        if (wcscmp(fd.cFileName, L".") != 0 && wcscmp(fd.cFileName, L"..") != 0)
            empty = false;
    } while (empty && FindNextFileW(h, &fd));
    FindClose(h);
    return empty;
}

// 545: a drive or a share at the start - a relative path would lead to the program's current folder
static bool GcIsFullPath(const std::wstring& path)
{
    return GcExact(path).compare(0, 4, L"\\\\?\\") == 0;
}

static std::wstring GcDefaultParentFolder(CGcFrame* f)
{
    // 452: the page's folder (not inside a repository) is where the user is
    if (f->PageActive() && !f->Page.Folder.empty())
        return f->Page.Folder;
    CGcTabRepo* repo = f->ContextRepo(); // (on the page: the repository tab active before it)
    if (repo != nullptr)
        return SalGitParentFolder(repo->Paths.TopLevel);
    std::wstring repos = GcExpandEnv(L"%USERPROFILE%\\source\\repos");
    if (GetFileAttributesW(GcExact(repos).c_str()) != INVALID_FILE_ATTRIBUTES)
        return repos;
    std::wstring buf = GcExpandEnv(L"%USERPROFILE%");
    return buf;
}

// a clone that did not finish: the folder it created (only Git's files) is removed for good, never the
// user's data; TRUE = removed
bool GcCloneRemoveLeft(const CGcResult& res, bool created, const std::wstring& target)
{
    // 458 (R8-1): a clone ended by a cancelled sign-in question too - the refusal ended its job, so Git
    // never removed the folder itself (25 items left, .git among them). Review round 1 (V1-3): never a
    // clone that finished - a question of it cancelled while Git carried on (an LFS smudge's) left a
    // complete clone the user keeps
    if (!((res.Cancelled || res.SignIn.Cancelled) && created && !res.Ok()) || GetFileAttributesW(GcExact(target).c_str()) == INVALID_FILE_ATTRIBUTES)
        return false;
    std::wstring from = target;
    from.push_back(L'\0'); // double-null-terminated list
    SHFILEOPSTRUCTW op = {};
    op.wFunc = FO_DELETE;
    op.pFrom = from.c_str();
    op.fFlags = FOF_NO_UI;
    {
        CGcModalScope modal; // 455 P9 (rule 143)
        // plain path: the dialog refused a target Windows reads as another folder
        SHFileOperationW(&op);
    }
    return GetFileAttributesW(GcExact(target).c_str()) == INVALID_FILE_ATTRIBUTES;
}

void GcCloneDialog(CGcFrame* f, unsigned pageSerial)
{
    if (f->CloneRun && !SalGitRunEnded(f->CloneRun->State))
    {
        GcProgressShowRun(f, f->CloneRun, true); // 451: one clone at a time - its window
        return;
    }
    CGcForm form;
    form.Title = GcStr(IDS_G_CLONE_TITLE);
    form.WidthDip = 520;
    int url = form.AddEdit(GcStr(IDS_G_CLONE_URL), std::wstring(), GcStr(IDS_G_CLONE_URLCUE));
    int parent = form.AddFolder(GcStr(IDS_G_CLONE_PARENT), GcDefaultParentFolder(f));
    int name = form.AddEdit(GcStr(IDS_G_CLONE_NAME), std::wstring());
    form.AddSection(GcStr(IDS_G_ADVANCED));
    int branch = form.AddEdit(GcStr(IDS_G_CLONE_BRANCH), std::wstring(), GcStr(IDS_G_CLONE_BRANCHCUE));
    int recurse = form.AddCheck(GcStr(IDS_G_CLONE_RECURSE), true);
    int shallow = form.AddCheck(GcStr(IDS_G_CLONE_SHALLOW), false);
    form.OkCancel(GcStr(IDS_G_CLONE_BTN));
    form.Required = {url};
    bool nameEdited = false;
    std::string lastAuto;
    form.OnChange = [&](CGcForm& fm, int field)
    {
        if (field == url)
        {
            std::string n = GcNameFromUrl(fm.GetU8(url));
            if (!nameEdited || fm.GetU8(name) == lastAuto)
            {
                fm.SetValue(name, GcW(n));
                lastAuto = n;
                nameEdited = false;
            }
        }
        else if (field == name && fm.GetU8(name) != lastAuto)
            nameEdited = true;
    };
    std::wstring target;
    form.Validate = [&](CGcForm& fm, int b)
    {
        std::string u = fm.GetU8(url);
        if (u.empty())
        {
            fm.Error(GcStr(IDS_E_NOTEMPTY));
            fm.Focus(url);
            return false;
        }
        if (SalGitUrlHasPassword(u))
        {
            fm.Error(GcStr(IDS_E_URLPASSWORD));
            fm.Focus(url);
            return false;
        }
        std::wstring p = fm.Get(parent), n = fm.Get(name);
        if (p.empty() || n.empty() || n.find_first_of(L"\\/:*?\"<>|") != std::wstring::npos)
        {
            fm.Error(GcStr(IDS_E_NOTEMPTY));
            fm.Focus(n.empty() ? name : parent);
            return false;
        }
        while (!p.empty() && p.back() == L'\\')
            p.pop_back();
        target = p + L"\\" + n;
        if (!GcIsFullPath(target))
        {
            fm.Error(GcStr(IDS_E_NOTFULLPATH));
            fm.Focus(parent);
            return false;
        }
        if (SalPathWin32AltersW(target.c_str())) // 545: Git would work in another folder
        {
            fm.Error(GcAlteredText(target));
            fm.Focus(SalPathWin32AltersW(n.c_str()) ? name : parent);
            return false;
        }
        if (!GcFolderUsable(target))
        {
            fm.Error(GcFormatStr(IDS_E_FOLDEREXISTS, target.c_str()));
            fm.Focus(name);
            return false;
        }
        return true;
    };
    if (form.Show(f->HWindow) != IDOK)
        return;
    std::wstring parentDir = form.Get(parent);
    while (!parentDir.empty() && parentDir.back() == L'\\')
        parentDir.pop_back();
    GcCreateFolders(parentDir);
    std::vector<std::wstring> args = {L"clone", L"--progress"};
    if (form.Checked(recurse))
        args.push_back(L"--recurse-submodules");
    if (form.Checked(shallow))
    {
        args.push_back(L"--depth");
        args.push_back(L"1");
    }
    std::wstring br = form.Get(branch);
    if (!br.empty())
    {
        args.push_back(L"--branch");
        args.push_back(br);
    }
    args.push_back(L"--end-of-options");
    args.push_back(form.Get(url));
    args.push_back(target);
    HWND hwnd = f->HWindow;
    auto res = std::make_shared<CGcResult>();
    auto signIn = std::make_shared<CGcSignInFailure>(); // 457
    // a cancelled clone removes the folder only when the clone created it (it did not exist)
    bool created = GetFileAttributesW(GcExact(target).c_str()) == INVALID_FILE_ATTRIBUTES;
    // 451: the clone's run - no tab yet (TabId 0); its window and the strip show it
    std::wstring leaf = target;
    while (!leaf.empty() && leaf.back() == L'\\')
        leaf.pop_back();
    size_t cut = leaf.find_last_of(L"\\/");
    if (cut != std::wstring::npos)
        leaf = leaf.substr(cut + 1);
    std::vector<CGcRunStep> steps(1);
    steps[0].Kind = sgstClone;
    steps[0].Class = gccNetwork;
    steps[0].Title = GcFormatStr(IDS_PW_ST_CLONE, target.c_str());
    if (f->CloneRun)
        f->AckRun(f->CloneRun);
    std::shared_ptr<CGcOpRun> crun = f->NewRun(nullptr, IDS_OP_CLONE, steps, std::wstring());
    crun->Repo = leaf;
    crun->Target = target;
    std::string urlU8 = GcU8(form.Get(url));
    crun->Subject = GcW(SalGitRedact(urlU8));
    crun->Contact = GcW(SalGitUrlHost(urlU8));
    f->CloneRun = crun;
    f->CloneCancel = crun->Cancel;
    f->NoteOps();
    f->TickRuns();
    DWORD ae = GcAsync(
        hwnd,
        [args, parentDir, res, crun, hwnd, leaf, signIn]()
        {
            CGcRun run;
            run.Args = args;
            run.Dir = parentDir;
            run.Class = gccNetwork;
            run.SignInOwner = hwnd; // 457: a sign-in question goes to the Git window (no tab yet)
            run.TabTitle = leaf;
            crun->Attach(run, 0);
            crun->BeginStep(0, GcCommandText(run));
            *res = GcRun(run);
            if (!res->Ok() && !res->Cancelled)
                *signIn = GcSignInFailure(nullptr, *res);
            crun->EndStep(0, res->Ok() ? gssDone : res->Cancelled ? gssStopped
                                                                  : gssFailed);
        },
        [f, res, target, created, crun, pageSerial, signIn]()
        {
            // (458 R7-4: a running clone counts in AnyBusy - the window's close waits for this cleanup)
            if (f->CloneCancel == crun->Cancel)
                f->CloneCancel.reset();
            f->NoteOps();
            if (GcCloneRemoveLeft(*res, created, target))
            {
                crun->OutcomeId = IDS_PW_OUT_CLONEGONE;
                crun->OutcomeArg = target;
            }
            std::wstring message = res->Cancelled || res->Ok() ? std::wstring() : res->Message();
            if (!res->Cancelled && !res->Ok() && signIn->Is) // 457 (no Sign In: no repository yet)
            {
                message = signIn->Text + (message.empty() ? L"" : L"\n\n" + message);
                crun->SignInText = signIn->Text;
            }
            f->FinishRun(crun, *res, false, message);
            if (res->Ok())
                f->OpenPath(target, true, pageSerial); // 452: the page it was started on, if it still exists
            if (f->ClosePending && !f->AnyBusy())      // 458 (R7-4): a close that waited for the clone
                PostMessageW(f->HWindow, WM_CLOSE, 0, 0);
        });
    if (ae != 0)
    {
        // 458 review round 1 (V1-4): no worker - the clone never started: the window is not busy with it
        // (CloneCancel counts in AnyBusy: a close waited for ever) and its run says why
        if (f->CloneCancel == crun->Cancel)
            f->CloneCancel.reset();
        f->NoteOps();
        CGcResult nr;
        nr.StartError = ae;
        crun->EndStep(0, gssFailed);
        f->FinishRun(crun, nr, false, GcAsyncFailText(ae));
        if (f->ClosePending && !f->AnyBusy())
            PostMessageW(f->HWindow, WM_CLOSE, 0, 0);
    }
}

void GcInitDialog(CGcFrame* f, const std::wstring& folderIn, unsigned pageSerial)
{
    CGcForm form;
    form.Title = GcStr(IDS_G_INIT_TITLE);
    form.WidthDip = 500;
    form.AddText(GcStr(IDS_G_INIT_TEXT), GcPal().Text2);
    int folder = form.AddFolder(GcStr(IDS_G_INIT_FOLDER), folderIn.empty() ? GcDefaultParentFolder(f) : folderIn);
    form.OkCancel(GcStr(IDS_G_INIT_BTN));
    form.Validate = [&](CGcForm& fm, int)
    {
        if (fm.Get(folder).empty())
        {
            fm.Error(GcStr(IDS_E_NOTEMPTY));
            return false;
        }
        if (!GcIsFullPath(fm.Get(folder)))
        {
            fm.Error(GcStr(IDS_E_NOTFULLPATH));
            return false;
        }
        if (SalPathWin32AltersW(fm.Get(folder).c_str())) // 545: Git would work in another folder
        {
            fm.Error(GcAlteredText(fm.Get(folder)));
            return false;
        }
        return true;
    };
    if (form.Show(f->HWindow) != IDOK)
        return;
    std::wstring dir = form.Get(folder);
    while (dir.size() > 3 && dir.back() == L'\\')
        dir.pop_back();
    GcCreateFolders(dir);
    auto res = std::make_shared<CGcResult>();
    f->Progress(IDS_OP_INIT, std::wstring(), -1);
    DWORD ae = GcAsync(
        f->HWindow, [dir, res]()
        { *res = GcRunPlain({L"init"}, dir); },
        [f, res, dir, pageSerial]()
        {
            f->EndProgress();
            if (!res->Ok())
            {
                f->ShowError(IDS_OP_INIT, res->Message());
                return;
            }
            GcPostMainRequest(gmrPanelRefresh, dir);
            // 452: the page shown for this folder - or for a folder inside it - no longer says it
            // is not a repository (a menu route appends the new repository's tab and leaves the
            // page - review 452); compared component by component (the file system's identity)
            if (f->Page.Exists && !f->Page.Folder.empty() && GcFolderIsWithin(f->Page.Folder, dir))
            {
                f->Page.Folder.clear();
                f->UpdateTabs();
            }
            f->OpenPath(dir, true, pageSerial);
        });
    if (ae != 0) // (458 review round 1, V1-4: no worker - the progress ends with the reason)
        f->ShowError(IDS_OP_INIT, GcAsyncFailText(ae));
}

// ---------------------------------------------------------------------------
// operation dialogs

bool GcBranchDialog(CGcFrame* f, const std::string& startOid, const std::wstring& startText, CGcBranchReq* r)
{
    CGcTabRepo* repo = f->Repo();
    CGcForm form;
    form.Title = GcStr(IDS_G_BRANCH_TITLE);
    form.WidthDip = 460;
    int name = form.AddEdit(GcStr(IDS_G_BRANCH_NAME), std::wstring());
    form.AddText(GcFormatStr(IDS_G_STARTAT, startText.c_str()), GcPal().Text2);
    int co = form.AddCheck(GcStr(IDS_G_BRANCH_CHECKOUT), true);
    form.OkCancel(GcStr(IDS_G_BRANCH_BTN));
    form.Required = {name};
    form.Validate = [&](CGcForm& fm, int)
    {
        std::string n = fm.GetU8(name);
        if (!GcValidRefName(n))
        {
            fm.Error(GcFormatStr(IDS_E_INVALIDNAME, GcW(n).c_str()));
            fm.Focus(name);
            return false;
        }
        if (repo != nullptr && repo->FindRef("refs/heads/" + n) != nullptr)
        {
            fm.Error(GcFormatStr(IDS_G_EXISTS, GcW(n).c_str()));
            fm.Focus(name);
            return false;
        }
        return true;
    };
    if (form.Show(f->HWindow) != IDOK)
        return false;
    r->Name = form.GetU8(name);
    r->Start = startOid;
    r->Checkout = form.Checked(co);
    return true;
}

bool GcTagDialog(CGcFrame* f, const std::wstring& targetText, CGcTagReq* r)
{
    CGcTabRepo* repo = f->Repo();
    CGcForm form;
    form.Title = GcStr(IDS_G_TAG_TITLE);
    form.WidthDip = 480;
    int name = form.AddEdit(GcStr(IDS_G_TAG_NAME), std::wstring());
    form.AddText(GcFormatStr(IDS_G_STARTAT, targetText.c_str()), GcPal().Text2);
    int msg = form.AddMultiEdit(GcStr(IDS_G_TAG_MESSAGE), std::wstring(), 3);
    bool hasRemote = repo != nullptr && !repo->Remotes.empty();
    // disabled with its reason (V2-18)
    int push = form.AddCheck(GcStr(hasRemote ? IDS_G_TAG_PUSH : IDS_G_TAG_PUSHNOREMOTE), false);
    form.OkCancel(GcStr(IDS_G_TAG_BTN));
    form.Required = {name};
    form.Validate = [&](CGcForm& fm, int)
    {
        std::string n = fm.GetU8(name);
        if (!GcValidRefName(n))
        {
            fm.Error(GcFormatStr(IDS_E_INVALIDNAME, GcW(n).c_str()));
            fm.Focus(name);
            return false;
        }
        if (repo != nullptr && repo->FindRef("refs/tags/" + n) != nullptr)
        {
            fm.Error(GcFormatStr(IDS_G_EXISTS, GcW(n).c_str()));
            fm.Focus(name);
            return false;
        }
        return true;
    };
    if (!hasRemote)
        form.Fields[push].Enabled = false;
    if (form.Show(f->HWindow) != IDOK)
        return false;
    r->Name = form.GetU8(name);
    std::wstring m = form.Get(msg), clean;
    for (wchar_t c : m)
        if (c != L'\r')
            clean += c;
    r->Message = GcU8(clean);
    r->Push = hasRemote && form.Checked(push);
    return true;
}

bool GcStashDialog(CGcFrame* f, CGcStashReq* r)
{
    CGcTabRepo* repo = f->Repo();
    CGcForm form;
    form.Title = GcStr(IDS_G_STASH_TITLE);
    form.WidthDip = 460;
    std::wstring def = GcFormatStr(IDS_L_STASHMSG, GcW(repo != nullptr && !repo->HeadBranch.empty() ? repo->HeadBranch : "HEAD").c_str());
    int msg = form.AddEdit(GcStr(IDS_G_STASH_MESSAGE), std::wstring(), def);
    int keep = form.AddCheck(GcStr(IDS_G_STASH_KEEPINDEX), false);
    int untracked = form.AddCheck(GcStr(IDS_G_STASH_UNTRACKED), false);
    form.OkCancel(GcStr(IDS_G_STASH_BTN));
    if (form.Show(f->HWindow) != IDOK)
        return false;
    r->Message = form.GetU8(msg);
    r->KeepIndex = form.Checked(keep);
    r->Untracked = form.Checked(untracked);
    return true;
}

int GcResetDialog(CGcFrame* f, const std::wstring& branch, const std::wstring& target)
{
    CGcForm form;
    form.Title = GcStr(IDS_G_RESET_TITLE);
    form.WidthDip = 500;
    form.AddText(GcFormatStr(IDS_G_RESET_TEXT, branch.c_str(), target.c_str()));
    form.AddSection(GcStr(IDS_G_RESET_MODE));
    int soft = form.AddRadio(GcStr(IDS_L_SOFT), false);
    int mixed = form.AddRadio(GcStr(IDS_L_MIXED), true);
    int keep = form.AddRadio(GcStr(IDS_L_KEEP), false);
    int hard = form.AddRadio(GcStr(IDS_L_HARD), false);
    int warn = form.AddText(GcStr(IDS_G_RESET_HARDWARN), GcPal().Warning);
    form.OkCancel(GcStr(IDS_BTN_RESET));
    form.OnChange = [&](CGcForm& fm, int)
    { fm.Enable(warn, fm.Checked(hard)); };
    form.Fields[warn].Enabled = false;
    if (form.Show(f->HWindow) != IDOK)
        return -1;
    if (form.Checked(soft))
        return 0;
    if (form.Checked(keep))
        return 2;
    if (form.Checked(hard))
        return 3;
    (void)mixed;
    return 1;
}

// 455 G4: where a push of 'branch' goes by default - where Git pushes it (pushRemote /
// pushDefault / push.default), else its upstream; FALSE = neither known (the caller's default stays)
bool GcPushDefaults(CGcTabRepo* repo, const std::string& branch, std::string* remote, std::string* remoteBranch)
{
    const CSalGitRef* lr = repo->FindRef("refs/heads/" + branch);
    if (lr == nullptr)
        return false;
    std::string rm, rb;
    if (SalGitPushDest(branch, lr->Push, lr->PushRemote, &rm, &rb) && !rm.empty())
    {
        *remote = rm;
        *remoteBranch = rb.empty() ? branch : rb;
        return true;
    }
    if (lr->Upstream.compare(0, 13, "refs/remotes/") == 0)
    {
        std::string rest = lr->Upstream.substr(13);
        std::string best;
        for (const std::string& x : repo->Remotes)
            if (rest.compare(0, x.size() + 1, x + "/") == 0 && x.size() > best.size())
                best = x;
        if (!best.empty())
        {
            *remote = best;
            *remoteBranch = rest.substr(best.size() + 1);
            return true;
        }
    }
    return false;
}

bool GcPushDialog(CGcFrame* f, const std::string& branch, CGcPushReq* r)
{
    CGcTabRepo* repo = f->Repo();
    if (repo == nullptr)
        return false;
    if (repo->Remotes.empty())
    {
        f->ShowInfo(GcStr(IDS_L_NOREMOTES));
        return false;
    }
    std::vector<std::wstring> remotes;
    int remSel = 0;
    for (size_t i = 0; i < repo->Remotes.size(); i++)
    {
        remotes.push_back(GcW(repo->Remotes[i]));
        if (repo->Remotes[i] == r->Remote)
            remSel = (int)i;
    }
    std::vector<std::wstring> locals = GcRefNames(repo, 1, nullptr);
    int locSel = 0;
    for (size_t i = 0; i < locals.size(); i++)
        if (GcU8(locals[i]) == branch)
            locSel = (int)i;
    CGcForm form;
    form.Title = GcStr(IDS_G_PUSH_TITLE);
    form.WidthDip = 480;
    int rem = form.AddCombo(GcStr(IDS_G_PUSH_REMOTE), remotes, remSel);
    int loc = form.AddCombo(GcStr(IDS_G_PUSH_BRANCH), locals, locSel);
    int rb = form.AddEdit(GcStr(IDS_G_PUSH_REMOTEBRANCH), GcW(r->RemoteBranch));
    form.AddSection(GcStr(IDS_G_OPTIONS));
    int up = form.AddCheck(GcStr(IDS_G_PUSH_UPSTREAM), r->SetUpstream);
    int tags = form.AddCheck(GcStr(IDS_G_PUSH_TAGS), false);
    int force = form.AddCheck(GcStr(IDS_G_PUSH_FORCE), false);
    if (!GcConfigGet().Options.AllowForcePush)
        form.Fields[force].Enabled = false;
    form.OkCancel(GcStr(IDS_G_PUSH_BTN));
    form.OnChange = [&](CGcForm& fm, int field)
    {
        if (field == loc)
        {
            int s = fm.Sel(loc);
            if (s >= 0 && s < (int)locals.size())
            {
                std::string dr, db;
                if (GcPushDefaults(repo, GcU8(locals[s]), &dr, &db))
                {
                    fm.SetValue(rb, GcW(db));
                    for (size_t i = 0; i < repo->Remotes.size(); i++)
                        if (repo->Remotes[i] == dr)
                            fm.SetSel(rem, (int)i);
                }
                else
                    fm.SetValue(rb, locals[s]);
                const CSalGitRef* lr = repo->FindRef("refs/heads/" + GcU8(locals[s]));
                fm.SetChecked(up, lr == nullptr || lr->Upstream.empty());
            }
        }
    };
    form.Validate = [&](CGcForm& fm, int)
    {
        std::string n = fm.GetU8(rb);
        if (!n.empty() && !GcValidRefName(n))
        {
            fm.Error(GcFormatStr(IDS_E_INVALIDNAME, GcW(n).c_str()));
            fm.Focus(rb);
            return false;
        }
        return true;
    };
    if (form.Show(f->HWindow) != IDOK)
        return false;
    int rs = form.Sel(rem), ls = form.Sel(loc);
    r->Remote = rs >= 0 && rs < (int)repo->Remotes.size() ? repo->Remotes[rs] : repo->Remotes.front();
    r->Branch = ls >= 0 && ls < (int)locals.size() ? GcU8(locals[ls]) : branch;
    r->RemoteBranch = form.GetU8(rb);
    if (r->RemoteBranch.empty())
        r->RemoteBranch = r->Branch;
    r->SetUpstream = form.Checked(up);
    r->Tags = form.Checked(tags);
    r->Force = form.Checked(force);
    return true;
}

bool GcPullDialog(CGcFrame* f, CGcPullReq* r)
{
    CGcTabRepo* repo = f->Repo();
    if (repo == nullptr)
        return false;
    if (repo->Remotes.empty())
    {
        f->ShowInfo(GcStr(IDS_L_NOREMOTES));
        return false;
    }
    std::vector<std::wstring> remotes;
    int remSel = 0;
    for (size_t i = 0; i < repo->Remotes.size(); i++)
    {
        remotes.push_back(GcW(repo->Remotes[i]));
        if (repo->Remotes[i] == r->Remote)
            remSel = (int)i;
    }
    auto branchesOf = [repo](const std::string& remote)
    {
        std::vector<std::wstring> b;
        for (const CSalGitRef& ref : repo->Refs)
            if (ref.Kind == sgrkRemote && !SalGitIsRemoteHeadRef(ref) && ref.Name.compare(0, remote.size() + 1, remote + "/") == 0)
                b.push_back(GcW(ref.Name.substr(remote.size() + 1)));
        return b;
    };
    std::string upBranch;
    if (repo->Upstream.compare(0, 13 + r->Remote.size() + 1, "refs/remotes/" + r->Remote + "/") == 0)
        upBranch = repo->Upstream.substr(13 + r->Remote.size() + 1);
    CGcForm form;
    form.Title = GcStr(IDS_G_PULL_TITLE);
    form.WidthDip = 500;
    int rem = form.AddCombo(GcStr(IDS_G_PUSH_REMOTE), remotes, remSel);
    int br = form.AddComboEdit(GcStr(IDS_G_PULL_BRANCH), branchesOf(r->Remote), GcW(upBranch));
    form.AddSection(GcStr(IDS_G_PULL_MODE));
    int mMerge = form.AddRadio(GcStr(IDS_L_PULLMODE_MERGE), r->Mode == sgpmMerge || r->Mode == sgpmUnset);
    int mRebase = form.AddRadio(GcStr(IDS_L_PULLMODE_REBASE), r->Mode == sgpmRebase);
    int mFf = form.AddRadio(GcStr(IDS_L_PULLMODE_FF), r->Mode == sgpmFastForwardOnly);
    form.AddSection(GcStr(IDS_G_OPTIONS));
    int stash = form.AddCheck(GcStr(IDS_G_PULL_STASH), r->Stash);
    form.OkCancel(GcStr(IDS_G_PULL_BTN));
    (void)mMerge;
    if (form.Show(f->HWindow) != IDOK)
        return false;
    int rs = form.Sel(rem);
    std::string remote = rs >= 0 && rs < (int)repo->Remotes.size() ? repo->Remotes[rs] : repo->Remotes.front();
    std::string branch = form.GetU8(br);
    // 455 G2, G3: the upstream (also a local one, remote ".") is pulled by Git's own `git pull`;
    // another branch by its full name - a short one loses to a tag of the same name
    std::string upRemote = repo->Upstream.compare(0, 11, "refs/heads/") == 0 ? std::string(".")
                           : !upBranch.empty()                               ? r->Remote
                                                                             : std::string();
    std::string remoteArg = upRemote == "." && rs == remSel && branch.empty() ? std::string() : remote;
    std::vector<std::string> target = SalGitDialogPullTarget(upRemote, upBranch, remoteArg, branch);
    r->Remote = target.size() >= 1 ? target[0] : std::string();
    r->Branch = target.size() >= 2 ? target[1] : std::string();
    // the radios changed only for this pull (Q049); untouched, the effective mode stays (an unset one
    // keeps "fast-forward, else ask")
    int chosen = form.Checked(mRebase) ? sgpmRebase : form.Checked(mFf) ? sgpmFastForwardOnly
                                                                        : sgpmMerge;
    int shown = r->Mode == sgpmUnset ? sgpmMerge : r->Mode;
    if (chosen != shown)
        r->Mode = chosen;
    r->Stash = form.Checked(stash);
    return true;
}

bool GcFetchDialog(CGcFrame* f, CGcFetchReq* r)
{
    CGcTabRepo* repo = f->Repo();
    if (repo == nullptr)
        return false;
    if (repo->Remotes.empty())
    {
        f->ShowInfo(GcStr(IDS_L_NOREMOTES));
        return false;
    }
    std::vector<std::wstring> remotes = {GcStr(IDS_G_FETCH_ALL)};
    int sel = 0;
    for (size_t i = 0; i < repo->Remotes.size(); i++)
    {
        remotes.push_back(GcW(repo->Remotes[i]));
        if (repo->Remotes[i] == r->Remote && repo->Remotes.size() == 1)
            sel = (int)i + 1;
    }
    CGcForm form;
    form.Title = GcStr(IDS_G_FETCH_TITLE);
    form.WidthDip = 440;
    int rem = form.AddCombo(GcStr(IDS_G_PUSH_REMOTE), remotes, sel);
    int prune = form.AddCheck(GcStr(IDS_G_FETCH_PRUNE), r->Prune);
    int tags = form.AddCheck(GcStr(IDS_G_FETCH_TAGS), false);
    form.OkCancel(GcStr(IDS_G_FETCH_BTN));
    if (form.Show(f->HWindow) != IDOK)
        return false;
    int s = form.Sel(rem);
    r->Remote = s >= 1 && s - 1 < (int)repo->Remotes.size() ? repo->Remotes[s - 1] : std::string();
    r->Prune = form.Checked(prune);
    r->Tags = form.Checked(tags);
    return true;
}

bool GcPickRefDialog(CGcFrame* f, int titleId, int promptId, int kinds, std::string* ref, int okId)
{
    CGcTabRepo* repo = f->Repo();
    if (repo == nullptr)
        return false;
    std::vector<std::string> full;
    std::vector<std::wstring> names = GcRefNames(repo, kinds, &full);
    // the current branch is not a target
    for (size_t i = 0; i < full.size(); i++)
        if (!repo->HeadBranch.empty() && full[i] == "refs/heads/" + repo->HeadBranch)
        {
            full.erase(full.begin() + i);
            names.erase(names.begin() + i);
            break;
        }
    CGcForm form;
    form.Title = GcStr(titleId);
    form.WidthDip = 460;
    int combo = form.AddComboEdit(GcStr(promptId), names, names.empty() ? std::wstring() : names.front());
    form.OkCancel(okId != 0 ? GcStr(okId) : std::wstring());
    std::string result;
    form.Validate = [&](CGcForm& fm, int)
    {
        std::string t = fm.GetU8(combo);
        if (t.empty())
        {
            fm.Error(GcStr(IDS_E_NOTEMPTY));
            return false;
        }
        result.clear();
        for (size_t i = 0; i < names.size(); i++)
            if (GcU8(names[i]) == t)
                result = full[i];
        if (result.empty())
        {
            if (t[0] == '-')
            {
                fm.Error(GcFormatStr(IDS_E_INVALIDNAME, GcW(t).c_str()));
                return false;
            }
            result = t; // a commit or a name Git resolves
        }
        return true;
    };
    if (form.Show(f->HWindow) != IDOK)
        return false;
    *ref = result;
    return true;
}

bool GcNameDialog(CGcFrame* f, int titleId, int labelId, const std::string& initial, std::string* name, bool* checkbox, int checkLabelId)
{
    CGcForm form;
    form.Title = GcStr(titleId);
    if (!form.Title.empty() && form.Title.find(L'&') != std::wstring::npos)
    {
        std::wstring t;
        for (wchar_t c : form.Title)
            if (c != L'&')
                t += c;
        size_t dots = t.find(L"...");
        if (dots != std::wstring::npos)
            t = t.substr(0, dots);
        form.Title = t;
    }
    form.WidthDip = 440;
    int ed = form.AddEdit(GcStr(labelId), GcW(initial));
    int chk = -1;
    if (checkbox != nullptr)
        chk = form.AddCheck(GcStr(checkLabelId), *checkbox);
    form.OkCancel();
    form.Validate = [&](CGcForm& fm, int)
    {
        std::string n = fm.GetU8(ed);
        if (!GcValidRefName(n))
        {
            fm.Error(GcFormatStr(IDS_E_INVALIDNAME, GcW(n).c_str()));
            fm.Focus(ed);
            return false;
        }
        return true;
    };
    if (form.Show(f->HWindow) != IDOK)
        return false;
    *name = form.GetU8(ed);
    if (checkbox != nullptr)
        *checkbox = form.Checked(chk);
    return true;
}

bool GcIgnoreDialog(CGcFrame* f, const std::vector<CGcFileItem>& files, CGcIgnoreReq* r)
{
    if (files.empty())
        return false;
    const std::string& first = files.front().Path;
    std::string ext;
    size_t dot = first.rfind('.'), sl = first.rfind('/');
    if (dot != std::string::npos && (sl == std::string::npos || dot > sl + 1))
        ext = first.substr(dot);
    std::string folder = sl == std::string::npos ? std::string() : first.substr(0, sl);
    std::wstring names;
    for (size_t i = 0; i < files.size() && i < 3; i++)
        names += (i ? L", " : L"") + GcW(files[i].Path);
    if (files.size() > 3)
        names += L", ...";
    CGcForm form;
    form.Title = GcStr(IDS_G_IGNORE_TITLE);
    form.WidthDip = 500;
    int rThis = form.AddRadio(GcFormatStr(IDS_L_IGNORE_THIS, names.c_str()), true);
    int rExt = ext.empty() ? -1 : form.AddRadio(GcFormatStr(IDS_L_IGNORE_EXT, GcW("*" + ext).c_str()), false);
    int rFolder = folder.empty() ? -1 : form.AddRadio(GcFormatStr(IDS_L_IGNORE_FOLDER, GcW(folder + "/").c_str()), false);
    int where = form.AddCombo(GcStr(IDS_G_IGNORE_WHERE), {GcStr(IDS_G_IGNORE_GITIGNORE), GcStr(IDS_G_IGNORE_EXCLUDE)}, 0);
    form.OkCancel(GcStr(IDS_OP_IGNORE));
    (void)rThis;
    if (form.Show(f->HWindow) != IDOK)
        return false;
    std::string pattern;
    if (rExt >= 0 && form.Checked(rExt))
        pattern = SalGitIgnorePattern(first, sgikExtension);
    else if (rFolder >= 0 && form.Checked(rFolder))
        pattern = SalGitIgnorePattern(first, sgikFolder);
    else
        for (const CGcFileItem& fi : files)
            pattern += (pattern.empty() ? "" : "\n") + SalGitIgnorePattern(fi.Path, sgikThisFile);
    r->Pattern = pattern;
    r->Exclude = form.Sel(where) == 1;
    return !pattern.empty();
}

bool GcIdentityDialog(CGcFrame* f)
{
    CGcTabRepo* repo = f->Repo();
    if (repo == nullptr)
        return false;
    std::wstring localCfg = (repo->Paths.CommonDir.empty() ? repo->Paths.GitDir : repo->Paths.CommonDir) + L"\\config";
    CGcForm form;
    form.Title = GcStr(IDS_G_IDENTITY_TITLE);
    form.WidthDip = 480;
    form.AddText(GcStr(IDS_G_IDENTITY_TEXT), GcPal().Text2);
    int name = form.AddEdit(GcStr(IDS_G_IDENTITY_NAME), GcW(repo->UserName));
    int mail = form.AddEdit(GcStr(IDS_G_IDENTITY_EMAIL), GcW(repo->UserEmail));
    form.AddSection(GcStr(IDS_G_IDENTITY_SCOPE));
    int local = form.AddRadio(GcFormatStr(IDS_L_IDENTITY_LOCAL), false);
    int global = form.AddRadio(GcFormatStr(IDS_L_IDENTITY_GLOBAL, GcGlobalConfigFile().c_str()), true);
    form.OkCancel();
    CGcRepoCtx ctx = repo->Ctx();
    (void)global;
    form.Validate = [&](CGcForm& fm, int)
    {
        std::wstring n = fm.Get(name), m = fm.Get(mail);
        if (n.empty() || m.empty())
        {
            fm.Error(GcStr(IDS_E_NOTEMPTY));
            fm.Focus(n.empty() ? name : mail);
            return false;
        }
        const WCHAR* scope = fm.Checked(local) ? L"--local" : L"--global";
        std::wstring where = fm.Checked(local) ? localCfg : GcGlobalConfigFile();
        for (int i = 0; i < 2; i++)
        {
            CGcRun run = ctx.Make({L"config", scope, i == 0 ? L"user.name" : L"user.email", i == 0 ? n : m}, gccWrite);
            CGcResult r = GcRunPumped(run); // (458 review round 3, D: the window answers while Git runs)
            if (!r.Ok())
            {
                fm.Error(GcFormatStr(IDS_E_OPFAILED, GcStr(IDS_OP_CONFIG).c_str(), r.Message().c_str()));
                return false;
            }
        }
        (void)where;
        return true;
    };
    return form.Show(f->HWindow) == IDOK;
}

bool GcLfsPatternDialog(CGcFrame* f, bool untrack, std::string* pattern)
{
    CGcForm form;
    form.Title = GcStr(untrack ? IDS_G_LFS_UNTRACK : IDS_G_LFS_TRACK);
    form.WidthDip = 440;
    form.AddText(GcStr(IDS_G_LFS_TEXT), GcPal().Text2);
    int ed = form.AddEdit(GcStr(IDS_G_LFS_PATTERN), std::wstring(), L"*.psd");
    form.OkCancel();
    form.Validate = [&](CGcForm& fm, int)
    {
        std::string p = fm.GetU8(ed);
        if (p.empty() || p[0] == '-')
        {
            fm.Error(GcStr(IDS_E_NOTEMPTY));
            return false;
        }
        return true;
    };
    if (form.Show(f->HWindow) != IDOK)
        return false;
    *pattern = form.GetU8(ed);
    return true;
}

// ---------------------------------------------------------------------------
// Repository Settings

static void GcRemotesDialog(CGcFrame* f)
{
    CGcTabRepo* repo = f->Repo();
    if (repo == nullptr)
        return;
    CGcRepoCtx ctx = repo->Ctx();
    struct CRemote
    {
        std::string Name, Url;
    };
    auto read = [&]()
    {
        std::vector<CRemote> list;
        CGcResult r = GcRunPumped(ctx.Make({L"config", L"--get-regexp", L"-z", L"^remote\\..*\\.url$"})); // (458 review round 3, D)
        for (const std::string& rec : SalGitSplit(r.Out, '\0'))
        {
            size_t nl = rec.find('\n');
            if (nl == std::string::npos)
                continue;
            std::string key = rec.substr(0, nl);
            if (key.size() < 12)
                continue;
            list.push_back({key.substr(7, key.size() - 11), SalGitUrlWithoutPassword(rec.substr(nl + 1))});
        }
        return list;
    };
    std::vector<CRemote> remotes = read();
    auto itemsOf = [](const std::vector<CRemote>& l)
    {
        std::vector<std::wstring> items;
        // (458 R6-7: an address's whole user-info is redacted - a token written as the user name)
        for (const CRemote& r : l)
            items.push_back(GcW(r.Name) + L"    " + GcW(SalGitDisplayText(SalGitRedact(r.Url), 600, false)));
        return items;
    };
    CGcForm form;
    form.Title = GcStr(IDS_G_REMOTES_TITLE);
    form.WidthDip = 560;
    int list = form.AddList(GcStr(IDS_G_REMOTES_LIST), itemsOf(remotes), 8);
    form.AddButton(101, GcStr(IDS_G_REMOTES_ADD));
    form.AddButton(102, GcStr(IDS_G_REMOTES_EDIT));
    form.AddButton(103, GcStr(IDS_G_REMOTES_REMOVE));
    form.AddButton(IDOK, GcStr(IDS_P_CLOSE));
    form.LeftButtons = {101, 102, 103};
    auto edit = [&](CGcForm& parent, const CRemote* old)
    {
        CGcForm e;
        e.Title = GcStr(old != nullptr ? IDS_G_REMOTES_EDIT : IDS_G_REMOTES_ADD);
        for (std::wstring* t : {&e.Title})
        {
            std::wstring c;
            for (wchar_t ch : *t)
                if (ch != L'&')
                    c += ch;
            if (c.size() > 3 && c.compare(c.size() - 3, 3, L"...") == 0)
                c.resize(c.size() - 3);
            *t = c;
        }
        e.WidthDip = 480;
        int n = e.AddEdit(GcStr(IDS_G_REMOTES_NAME), old != nullptr ? GcW(old->Name) : (remotes.empty() ? L"origin" : L""));
        int u = e.AddEdit(GcStr(IDS_G_CLONE_URL), old != nullptr ? GcW(old->Url) : L"", GcStr(IDS_G_CLONE_URLCUE));
        e.OkCancel();
        e.Validate = [&](CGcForm& fm, int)
        {
            std::string name = fm.GetU8(n), url = fm.GetU8(u);
            if (!GcValidRefName(name) || name.find('/') != std::string::npos)
            {
                fm.Error(GcFormatStr(IDS_E_INVALIDNAME, GcW(name).c_str()));
                fm.Focus(n);
                return false;
            }
            if (url.empty())
            {
                fm.Error(GcStr(IDS_E_NOTEMPTY));
                fm.Focus(u);
                return false;
            }
            if (SalGitUrlHasPassword(url))
            {
                fm.Error(GcStr(IDS_E_URLPASSWORD));
                fm.Focus(u);
                return false;
            }
            std::vector<std::vector<std::wstring>> cmds;
            if (old == nullptr)
                cmds.push_back({L"remote", L"add", L"--", GcW(name), GcW(url)});
            else
            {
                if (name != old->Name)
                    cmds.push_back({L"remote", L"rename", L"--", GcW(old->Name), GcW(name)});
                if (url != old->Url)
                    cmds.push_back({L"remote", L"set-url", L"--", GcW(name), GcW(url)});
            }
            for (auto& c : cmds)
            {
                CGcResult r = GcRunPumped(ctx.Make(c, gccWrite)); // (458 review round 3, D)
                if (!r.Ok())
                {
                    fm.Error(GcFormatStr(IDS_E_OPFAILED, GcStr(IDS_OP_CONFIG).c_str(), r.Message().c_str()));
                    return false;
                }
            }
            return true;
        };
        return e.Show(parent.Hwnd) == IDOK;
    };
    auto refill = [&](CGcForm& fm)
    {
        remotes = read();
        HWND lb = fm.Fields[list].Ctl;
        SendMessageW(lb, LB_RESETCONTENT, 0, 0);
        for (const std::wstring& s : itemsOf(remotes))
            SendMessageW(lb, LB_ADDSTRING, 0, (LPARAM)s.c_str());
    };
    form.Validate = [&](CGcForm& fm, int b)
    {
        if (b == IDOK)
            return true;
        int s = fm.Sel(list);
        const CRemote* cur = s >= 0 && s < (int)remotes.size() ? &remotes[s] : nullptr;
        if (b == 101)
        {
            if (edit(fm, nullptr))
                refill(fm);
        }
        else if (b == 102 && cur != nullptr)
        {
            CRemote copy = *cur;
            if (edit(fm, &copy))
                refill(fm);
        }
        else if (b == 103 && cur != nullptr)
        {
            std::wstring q = GcFormatStr(IDS_G_REMOTES_QREMOVE, GcW(cur->Name).c_str());
            if (SalamanderGeneral->SalMessageBox(fm.Hwnd, GcU8(q).c_str(), GcU8(GcStr(IDS_PLUGINNAME)).c_str(),
                                                 MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES)
            {
                CGcResult r = GcRunPumped(ctx.Make({L"remote", L"remove", L"--", GcW(cur->Name)}, gccWrite)); // (458 review round 3, D)
                if (!r.Ok())
                    fm.Error(GcFormatStr(IDS_E_OPFAILED, GcStr(IDS_OP_CONFIG).c_str(), r.Message().c_str()));
                refill(fm);
            }
        }
        return false;
    };
    form.Show(f->HWindow);
    f->Refresh(repo, false);
}

void GcRepoSettingsDialog(CGcFrame* f)
{
    CGcTabRepo* repo = f->Repo();
    if (repo == nullptr)
        return;
    CGcRepoSettings& s = repo->Settings;
    CGcForm form;
    form.Title = GcFormatStr(IDS_G_REPOSET_TITLE, repo->Title().c_str());
    form.WidthDip = 520;
    form.AddText(repo->Paths.TopLevel, GcPal().Text2);
    form.AddSection(GcStr(IDS_G_PULL_MODE));
    if (repo->PullConfig != sgpmUnset)
    {
        int cfgId = repo->PullConfig == sgpmRebase ? IDS_L_PULLMODE_REBASE : repo->PullConfig == sgpmFastForwardOnly ? IDS_L_PULLMODE_FF
                                                                                                                     : IDS_L_PULLMODE_MERGE;
        form.AddText(GcFormatStr(IDS_G_PULL_CFG, GcNoMnemonic(GcStr(cfgId)).c_str()), GcPal().Text2);
    }
    int mAsk = form.AddRadio(GcStr(IDS_L_PULLMODE_ASK), s.PullMode == 0);
    int mMerge = form.AddRadio(GcStr(IDS_L_PULLMODE_MERGE), s.PullMode == 3);
    int mRebase = form.AddRadio(GcStr(IDS_L_PULLMODE_REBASE), s.PullMode == 1);
    int mFf = form.AddRadio(GcStr(IDS_L_PULLMODE_FF), s.PullMode == 2);
    if (repo->PullConfig != sgpmUnset) // the configuration decides: the choice would do nothing (V2-09)
        for (int r : {mAsk, mMerge, mRebase, mFf})
            form.Fields[r].Enabled = false;
    int stash = form.AddCheck(GcStr(IDS_G_PULL_STASH), s.StashBeforePull != FALSE);
    form.AddSection(GcStr(IDS_G_COMMIT));
    int signoff = form.AddCheck(GcStr(IDS_S_SIGNOFF), s.SignOff != FALSE);
    int pushAfter = form.AddCheck(GcStr(IDS_G_PUSHAFTER), s.PushAfterCommit != FALSE);
    form.AddSection(GcStr(IDS_G_SAFETY));
    int prot = form.AddEdit(GcStr(IDS_G_PROTECTED), GcW(s.Protected));
    int large = form.AddEdit(GcStr(IDS_G_NOLARGEWARN), GcW(s.NoLargeWarn), L".psd;.zip");
    form.AddButton(IDOK, GcStr(IDS_BTN_OK));
    form.AddButton(IDCANCEL, GcStr(IDS_BTN_CANCEL));
    form.AddButton(101, GcStr(IDS_G_REMOTES_BTN));
    form.AddButton(102, GcStr(IDS_G_IDENTITY_BTN));
    form.AddButton(103, GcStr(IDS_RS_SIGNIN)); // 457
    form.LeftButtons = {101, 102, 103};
    form.Validate = [&](CGcForm& fm, int b)
    {
        if (b == 101)
        {
            GcRemotesDialog(f);
            return false;
        }
        if (b == 103)
        {
            GcSignInDialog(f, repo->Id, std::string());
            return false;
        }
        if (b == 102)
        {
            if (GcIdentityDialog(f))
                f->Refresh(repo, false);
            return false;
        }
        return true;
    };
    (void)mAsk;
    if (form.Show(f->HWindow) != IDOK)
        return;
    s.PullMode = form.Checked(mRebase) ? 1 : form.Checked(mFf)  ? 2
                                         : form.Checked(mMerge) ? 3
                                                                : 0;
    s.StashBeforePull = form.Checked(stash);
    s.SignOff = form.Checked(signoff);
    s.PushAfterCommit = form.Checked(pushAfter);
    s.Protected = form.GetU8(prot);
    s.NoLargeWarn = form.GetU8(large);
    f->CommitSignOff = s.SignOff != FALSE;
    f->CommitPush = s.PushAfterCommit != FALSE;
    GcRepoTouch(s);
    GcPostMainRequest(gmrSaveConfig, std::wstring());
    f->UpdateCommitBar();
}

// ---------------------------------------------------------------------------
// Options

void GcOptionsDialog(HWND parent)
{
    CGcConfig cfg = GcConfigGet();
    CGcOptions& o = cfg.Options;
    CGcForm form;
    form.Title = GcStr(IDS_L_OPTIONS_TITLE);
    form.WidthDip = 520;
    // General
    form.AddPage(GcStr(IDS_L_TAB_GENERAL));
    int autoRefresh = form.AddCheck(GcStr(IDS_G_O_AUTOREFRESH), o.AutoRefresh != FALSE);
    int restore = form.AddCheck(GcStr(IDS_G_O_RESTORETABS), o.RestoreTabs != FALSE);
    // after the window's other check boxes (S14); its hint under the label, not under the box
    // 461 (FR-012): the auto-close after a clean success (every operation shows its window, FR-010)
    int progressWnd = form.AddCheck(GcStr(IDS_G_O_AUTOCLOSE), o.AutoCloseProgress != FALSE);
    int progressHint = form.AddText(GcStr(IDS_G_O_AUTOCLOSE_HINT), GcPal().Text2);
    form.Fields[progressHint].Indent = 17; // the check box's glyph and its gap at 100 %
    int recent = form.AddNumber(GcStr(IDS_G_O_RECENT), o.RecentSize);
    form.AddSection(GcStr(IDS_G_O_GIT));
    // 458 review round 3 (C): Options opened from Tandem Commander's menu before any Git window - the
    // Git Client did not know its git.exe yet ("Git was not found", the Passwords page read nothing and
    // said Git keeps no passwords): detected now, once
    CGcGitInfo g = GcDetectGitFromWindow(false);
    std::wstring gitText = g.State == ggsOk ? g.Path + L"  (" + GcFormatStr(IDS_ST_GIT, GcW(g.Version.Text).c_str()) + L", " +
                                                  (g.Lfs.Valid ? GcFormatStr(IDS_ST_LFS, GcW(g.Lfs.Text).c_str()) : GcStr(IDS_ST_NOLFS)) + L")"
                                            : GcGitUnusableText(g);
    int gitInfo = form.AddText(gitText, GcPal().Text2);
    form.AddText(GcStr(IDS_G_O_GITHINT), GcPal().Text2);
    // History
    form.AddPage(GcStr(IDS_L_TAB_HISTORY));
    int cap = form.AddNumber(GcStr(IDS_G_O_HISTORYCAP), o.HistoryCap);
    form.AddText(GcStr(IDS_G_O_HISTORYCAPHINT), GcPal().Text2);
    int dateKind = form.AddCombo(GcStr(IDS_G_O_DATEKIND), {GcStr(IDS_G_O_COMMITDATE), GcStr(IDS_G_O_AUTHORDATE)}, o.CommitDate ? 0 : 1);
    int relative = form.AddCheck(GcStr(IDS_G_O_RELATIVE), o.RelativeDates != FALSE);
    // Diff
    form.AddPage(GcStr(IDS_L_TAB_DIFF));
    int sbs = form.AddCombo(GcStr(IDS_G_O_DIFFVIEW), {GcStr(IDS_DF_UNIFIED), GcStr(IDS_DF_SIDEBYSIDE)}, o.DiffSideBySide ? 1 : 0);
    int ctxLines = form.AddNumber(GcStr(IDS_G_O_CONTEXT), o.DiffContext);
    int tab = form.AddNumber(GcStr(IDS_G_O_TABWIDTH), o.DiffTabWidth);
    int ignWs = form.AddCheck(GcStr(IDS_DF_IGNOREWS), o.DiffIgnoreWhitespace != FALSE);
    int showWs = form.AddCheck(GcStr(IDS_DF_SHOWWS), o.DiffShowWhitespace != FALSE);
    // Commit
    form.AddPage(GcStr(IDS_L_TAB_COMMIT));
    int ruler = form.AddCheck(GcStr(IDS_G_O_RULER), o.CommitRuler != FALSE);
    int largeMb = form.AddNumber(GcStr(IDS_G_O_LARGEMB), (int)o.LargeFileMB);
    // Remotes
    form.AddPage(GcStr(IDS_L_TAB_REMOTES));
    int quick = form.AddCheck(GcStr(IDS_G_O_QUICKSYNC), o.QuickSync != FALSE);
    int prune = form.AddCheck(GcStr(IDS_G_FETCH_PRUNE), o.FetchPrune != FALSE);
    int force = form.AddCheck(GcStr(IDS_G_O_ALLOWFORCE), o.AllowForcePush != FALSE);
    form.AddText(GcStr(IDS_G_O_ALLOWFORCEHINT), GcPal().Text2);
    int bg = form.AddCheck(GcStr(IDS_G_O_BGFETCH), o.BackgroundFetch != FALSE);
    int bgMin = form.AddNumber(GcStr(IDS_G_O_BGMINUTES), o.BackgroundFetchMinutes);
    form.AddText(GcStr(IDS_G_O_BGFETCHHINT), GcPal().Text2);
    // Passwords (457)
    form.AddPage(GcStr(IDS_G_O_PASSWORDS));
    CGcPasswordsPage passwords;
    passwords.Add(form, (int)form.Pages.size() - 1, 110);
    // Advanced
    form.AddPage(GcStr(IDS_L_TAB_ADVANCED));
    int snapDays = form.AddNumber(GcStr(IDS_G_O_SNAPDAYS), o.SnapshotDays);
    int snapKeep = form.AddNumber(GcStr(IDS_G_O_SNAPKEEP), o.SnapshotKeep);
    form.AddText(GcStr(IDS_G_O_SNAPHINT), GcPal().Text2);
    form.OkCancel();
    form.AddButton(101, GcStr(IDS_BTN_DETECT));
    form.LeftButtons.push_back(101); // (after the Passwords page's: it must not replace them)
    form.Validate = [&](CGcForm& fm, int b)
    {
        if (passwords.Button(fm, b))
            return false;
        if (b == 101)
        {
            CGcGitInfo ng = GcDetectGitFromWindow(true); // (458 review round 3, D: within a limit)
            fm.SetValue(gitInfo, ng.State == ggsOk ? ng.Path + L"  (" + GcFormatStr(IDS_ST_GIT, GcW(ng.Version.Text).c_str()) + L")"
                                                   : GcGitUnusableText(ng));
            return false;
        }
        return true;
    };
    if (form.Show(parent) != IDOK)
        return;
    // 457: the held changes of the Passwords page go into the store first (a failure is shown;
    // the other options are saved anyway)
    passwords.Apply(parent);
    o.CredentialMode = passwords.Mode(form);
    auto clamp = [](int v, int lo, int hi)
    { return v < lo ? lo : v > hi ? hi
                                  : v; };
    o.AutoRefresh = form.Checked(autoRefresh);
    o.RestoreTabs = form.Checked(restore);
    o.RecentSize = clamp(form.GetInt(recent, o.RecentSize), 1, GC_RECENT_MAX);
    o.AutoCloseProgress = form.Checked(progressWnd);
    o.HistoryCap = clamp(form.GetInt(cap, o.HistoryCap), 0, 10000000);
    o.CommitDate = form.Sel(dateKind) == 0;
    o.RelativeDates = form.Checked(relative);
    o.DiffSideBySide = form.Sel(sbs) == 1;
    o.DiffContext = clamp(form.GetInt(ctxLines, o.DiffContext), 0, 1000);
    o.DiffTabWidth = clamp(form.GetInt(tab, o.DiffTabWidth), 1, 16);
    o.DiffIgnoreWhitespace = form.Checked(ignWs);
    o.DiffShowWhitespace = form.Checked(showWs);
    o.CommitRuler = form.Checked(ruler);
    o.LargeFileMB = (unsigned long long)clamp(form.GetInt(largeMb, (int)o.LargeFileMB), 0, 1000000);
    o.QuickSync = form.Checked(quick);
    o.FetchPrune = form.Checked(prune);
    o.AllowForcePush = form.Checked(force);
    o.BackgroundFetch = form.Checked(bg);
    o.BackgroundFetchMinutes = clamp(form.GetInt(bgMin, o.BackgroundFetchMinutes), 1, 24 * 60);
    o.SnapshotDays = clamp(form.GetInt(snapDays, o.SnapshotDays), 1, 3650);
    o.SnapshotKeep = clamp(form.GetInt(snapKeep, o.SnapshotKeep), 1, 10000);
    CGcOptions copy = o;
    GcConfigChange([&](CGcConfig& c)
                   { c.Options = copy; });
}

void GcAboutDialog(HWND parent)
{
    CGcGitInfo g = GcDetectGitCached();
    std::wstring git = g.State == ggsOk ? GcFormatStr(IDS_ST_GIT, GcW(g.Version.Text).c_str()) + L", " +
                                              (g.Lfs.Valid ? GcFormatStr(IDS_ST_LFS, GcW(g.Lfs.Text).c_str()) : GcStr(IDS_ST_NOLFS))
                                        : GcStr(IDS_E_NOGIT);
    CGcForm form;
    form.Title = GcNoMnemonic(GcStr(IDS_M_ABOUT));
    form.IconKind = 1;
    form.WidthDip = 420;
    form.AddSection(GcStr(IDS_PLUGINNAME) + L" " + GcW(VERSINFO_VERSION));
    form.AddText(GcStr(IDS_PLUGIN_DESCRIPTION));
    form.AddText(git, GcPal().Text2);
    form.AddText(std::wstring(L"" VERSINFO_COPYRIGHT) + L"\n" + GcStr(IDS_L_LICENSE), GcPal().Text2);
    form.AddButton(IDOK, GcStr(IDS_BTN_OK));
    CGcModalScope modal;
    form.Show(parent);
}
