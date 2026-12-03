// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcframe.cpp - the Git window: its thread, layout, tabs, opening a repository (discovery,
// ownership, trust), loading refs / status / history on workers, menus and the command dispatch.

#include "precomp.h"
#include "gcframe.h"
#include "gccmds.h"
#include "gcdarkmenu.h"
#include "gcdialogs.h"
#include "gcops.h"
#include "gcwatch.h"
#include "gcdiffwnd.h"

#include <uxtheme.h>
#include <dwmapi.h>

// ---------------------------------------------------------------------------
// workers

static CThreadQueue GcWorkerQueue("Git Client Workers");
static std::atomic<int> GcWorkerCount{0};

class CGcWorker : public CThread
{
public:
    CGcWorker(HWND target, std::function<void()> work, std::function<void()> done)
        : CThread("Git Client Worker"), Target(target), Work(std::move(work)), Done(std::move(done)) {}
    virtual unsigned Body() override
    {
        CALL_STACK_MESSAGE1("CGcWorker::Body()");
        if (Work)
            Work();
        if (Done)
        {
            auto* d = new std::function<void()>(std::move(Done));
            if (Target == NULL || !IsWindow(Target) || !PostMessageW(Target, WM_GC_ASYNC, 0, (LPARAM)d))
                delete d;
        }
        GcWorkerCount--;
        return 0;
    }

private:
    HWND Target;
    std::function<void()> Work, Done;
};

void GcAsync(HWND target, std::function<void()> work, std::function<void()> done)
{
    GcWorkerCount++;
    CGcWorker* w = new CGcWorker(target, std::move(work), std::move(done));
    if (w->Create(GcWorkerQueue) == NULL)
    {
        GcWorkerCount--;
        delete w;
    }
}

int GcWorkersRunning()
{
    return GcWorkerCount.load();
}

BOOL GcWorkersStop(int waitMs)
{
    return GcWorkerQueue.KillAll(FALSE, waitMs);
}

// ---------------------------------------------------------------------------
// the one Git window (SourceTree's model: one window, a tab per repository)

static SRWLOCK GcFrameLock = SRWLOCK_INIT;
static HWND GcFrameHwnd = NULL;
static bool GcFrameStarting = false;
static std::vector<std::wstring> GcFramePendingPaths;

HWND GcMainFrameWindow()
{
    AcquireSRWLockShared(&GcFrameLock);
    HWND h = GcFrameHwnd;
    ReleaseSRWLockShared(&GcFrameLock);
    return h;
}

void GcBroadcast(UINT msg, WPARAM wParam, LPARAM lParam)
{
    HWND h = GcMainFrameWindow();
    if (h != NULL)
        PostMessageW(h, msg, wParam, lParam);
}

void GcOpenWindow(const std::vector<std::wstring>& paths)
{
    AcquireSRWLockExclusive(&GcFrameLock);
    HWND h = GcFrameHwnd;
    if (h == NULL && GcFrameStarting)
    {
        // the window is being created: it takes the paths when it is ready
        for (const std::wstring& p : paths)
            GcFramePendingPaths.push_back(p);
        ReleaseSRWLockExclusive(&GcFrameLock);
        return;
    }
    if (h == NULL)
        GcFrameStarting = true;
    ReleaseSRWLockExclusive(&GcFrameLock);
    if (h != NULL)
    {
        for (const std::wstring& p : paths)
            PostMessageW(h, WM_GC_OPENPATH, 0, (LPARAM) new std::wstring(p));
        if (IsIconic(h))
            ShowWindow(h, SW_RESTORE);
        SetForegroundWindow(h);
        return;
    }
    CGcFrameThread* t = new CGcFrameThread(paths);
    if (t->Create(GcThreadQueue) == NULL)
    {
        delete t;
        AcquireSRWLockExclusive(&GcFrameLock);
        GcFrameStarting = false;
        ReleaseSRWLockExclusive(&GcFrameLock);
    }
}

static bool GcEditHasFocus()
{
    HWND f = GetFocus();
    if (f == NULL)
        return false;
    WCHAR cls[16];
    return GetClassNameW(f, cls, 16) > 0 && _wcsicmp(cls, L"Edit") == 0;
}

unsigned CGcFrameThread::Body()
{
    CALL_STACK_MESSAGE1("CGcFrameThread::Body()");
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); // Rec13
    OleInitialize(NULL);                                                      // IFileOperation, drag and drop
    CGcFrame* frame = new CGcFrame;
    bool ok = frame->CreateFrame(Paths);
    AcquireSRWLockExclusive(&GcFrameLock);
    GcFrameStarting = false;
    GcFrameHwnd = ok ? frame->HWindow : NULL;
    std::vector<std::wstring> pending;
    pending.swap(GcFramePendingPaths);
    ReleaseSRWLockExclusive(&GcFrameLock);
    if (ok)
    {
        for (const std::wstring& p : pending)
            PostMessageW(frame->HWindow, WM_GC_OPENPATH, 0, (LPARAM) new std::wstring(p));
        MSG msg;
        while (GetMessageW(&msg, NULL, 0, 0))
        {
            HWND top = frame->HWindow;
            bool skipAccel = false;
            if (msg.message == WM_KEYDOWN && GcEditHasFocus())
            {
                // the edit's own keys win: Ctrl+C / V / X / A / Z, Delete, Home, End, ...
                bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
                bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
                UINT vk = (UINT)msg.wParam;
                if (!alt && (!ctrl || (!shift && (vk == 'C' || vk == 'V' || vk == 'X' || vk == 'A' || vk == 'Z' || vk == VK_DELETE ||
                                                  vk == VK_BACK || vk == VK_LEFT || vk == VK_RIGHT || vk == VK_HOME || vk == VK_END))))
                    skipAccel = vk != VK_F5 && vk != VK_F6 && vk != VK_F1 && vk != VK_ESCAPE && !(vk == VK_RETURN && ctrl);
            }
            if (top != NULL && frame->Accel != NULL && !skipAccel && (msg.hwnd == top || IsChild(top, msg.hwnd)) &&
                TranslateAcceleratorW(top, frame->Accel, &msg))
                continue;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    AcquireSRWLockExclusive(&GcFrameLock);
    GcFrameHwnd = NULL;
    ReleaseSRWLockExclusive(&GcFrameLock);
    delete frame;
    OleUninitialize();
    return 0;
}

// ---------------------------------------------------------------------------
// CGcTabRepo

std::wstring CGcTabRepo::Title() const
{
    std::wstring t = Paths.TopLevel;
    size_t s = t.find_last_of(L'\\');
    std::wstring name = s != std::wstring::npos && s + 1 < t.size() ? t.substr(s + 1) : t;
    if (Paths.LinkedWorktree)
        return GcFormatStr(IDS_L_WORKTREE, name.c_str());
    return name;
}

// ---------------------------------------------------------------------------
// CGcFrame

CGcFrame::CGcFrame()
{
    Sidebar.Frame = this;
    History.Frame = this;
    Changed.Frame = this;
    Changed.Kind = 0;
    Details.Frame = this;
    StagedList.Frame = this;
    StagedList.Kind = 1;
    UnstagedList.Frame = this;
    UnstagedList.Kind = 2;
}

CGcFrame::~CGcFrame()
{
    if (Accel != NULL)
        DestroyAcceleratorTable(Accel);
}

CGcTabRepo* CGcFrame::TabById(int id)
{
    for (auto& t : Tabs)
        if (t->Id == id)
            return t.get();
    return nullptr;
}

static ACCEL GcAccels[] = {
    {FVIRTKEY, VK_F5, CM_REFRESH},
    {FVIRTKEY | FCONTROL, '1', CM_FILESTATUS},
    {FVIRTKEY | FCONTROL, '2', CM_HISTORY},
    {FVIRTKEY | FCONTROL | FSHIFT, 'C', CM_FOCUSCOMMIT},
    {FVIRTKEY | FCONTROL, VK_RETURN, CM_COMMIT},
    {FVIRTKEY | FCONTROL | FSHIFT, VK_RETURN, CM_STAGEALLCOMMIT},
    {FVIRTKEY | FCONTROL | FSHIFT, 'L', CM_PULL},
    {FVIRTKEY | FCONTROL | FSHIFT, 'P', CM_PUSH},
    {FVIRTKEY | FCONTROL | FSHIFT, 'F', CM_FETCH},
    {FVIRTKEY | FCONTROL | FSHIFT, 'B', CM_BRANCH},
    {FVIRTKEY | FCONTROL | FSHIFT, 'M', CM_MERGE},
    {FVIRTKEY | FCONTROL | FSHIFT, 'T', CM_TAG},
    {FVIRTKEY | FCONTROL | FSHIFT, 'S', CM_STASH},
    {FVIRTKEY | FCONTROL | FSHIFT, 'R', CM_DISCARD},
    {FVIRTKEY | FCONTROL | FSHIFT, 'U', CM_CHECKOUT},
    {FVIRTKEY | FCONTROL | FSHIFT, VK_OEM_COMMA, CM_REPOSETTINGS},
    {FVIRTKEY | FCONTROL | FSHIFT, VK_OEM_PLUS, CM_STAGE},
    {FVIRTKEY | FCONTROL | FSHIFT, VK_ADD, CM_STAGE},
    {FVIRTKEY | FCONTROL | FSHIFT, VK_OEM_MINUS, CM_UNSTAGE},
    {FVIRTKEY | FCONTROL | FSHIFT, VK_SUBTRACT, CM_UNSTAGE},
    {FVIRTKEY | FCONTROL, 'D', CM_SHOWDIFF},
    {FVIRTKEY, VK_F3, CM_VIEWFILE},
    {FVIRTKEY, VK_F4, CM_EDITFILE},
    {FVIRTKEY | FCONTROL, VK_DELETE, CM_REMOVE},
    {FVIRTKEY | FSHIFT | FALT, 'T', CM_TERMINAL},
    {FVIRTKEY | FSHIFT | FALT, 'R', CM_REMOTESTATUS},
    {FVIRTKEY | FCONTROL | FSHIFT, 'O', CM_OPENREPO},
    {FVIRTKEY | FCONTROL, 'T', CM_NEWTAB},
    {FVIRTKEY | FCONTROL, 'W', CM_CLOSETAB},
    {FVIRTKEY | FCONTROL, VK_TAB, CM_NEXTTAB},
    {FVIRTKEY | FCONTROL | FSHIFT, VK_TAB, CM_PREVTAB},
    {FVIRTKEY | FALT, VK_DOWN, CM_NAV_PARENT},
    {FVIRTKEY | FALT, VK_UP, CM_NAV_CHILD},
    {FVIRTKEY | FALT, VK_LEFT, CM_NAV_BACK},
    {FVIRTKEY | FALT, VK_RIGHT, CM_NAV_FORWARD},
    {FVIRTKEY | FCONTROL, 'J', CM_FIND},
    {FVIRTKEY | FCONTROL, 'C', CM_COPY},
    {FVIRTKEY | FCONTROL, 'Z', CM_UNDO},
    {FVIRTKEY, VK_F6, CM_NEXTPANE},
    {FVIRTKEY | FSHIFT, VK_F6, CM_PREVPANE},
    {FVIRTKEY, VK_ESCAPE, CM_ESCAPE},
    {FVIRTKEY, VK_F1, CM_HELPF1},
};

bool CGcFrame::CreateFrame(const std::vector<std::wstring>& openPaths)
{
    GcRegisterWidgetClasses();
    WNDCLASSEXW wc = {sizeof(wc)};
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = CGcWnd::StaticProc;
    wc.hInstance = DLLInstance;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.lpszClassName = GC_FRAME_CLASS;
    wc.hIcon = GcCreateSvgIcon(IDR_GC_APPICON, GetSystemMetrics(SM_CXICON));
    wc.hIconSm = GcCreateSvgIcon(IDR_GC_APPICON, GetSystemMetrics(SM_CXSMICON));
    RegisterClassExW(&wc);

    CGcConfig cfg = GcConfigGet();
    SidebarW = cfg.Window.SidebarWidth;
    LowerRatio = cfg.Window.LowerRatio;
    FilesRatio = cfg.Window.FilesRatio;
    StatusSplit = cfg.Window.StatusSplit;
    CommitH = cfg.Window.CommitBoxHeight;
    SidebarVisible = cfg.Window.SidebarVisible != FALSE;

    // the default: 1280 x 800 DIP or 85 % of the work area of the main window's monitor
    HWND mainWnd = SalamanderGeneral->GetMainWindowHWND();
    HMONITOR mon = MonitorFromWindow(mainWnd, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi = {sizeof(mi)};
    GetMonitorInfoW(mon, &mi);
    UINT mdpi = GetDpiForWindow(mainWnd);
    int w = (std::min)(GcDip(1280, mdpi), (int)((mi.rcWork.right - mi.rcWork.left) * 85 / 100));
    int h = (std::min)(GcDip(800, mdpi), (int)((mi.rcWork.bottom - mi.rcWork.top) * 85 / 100));
    int x = mi.rcWork.left + ((mi.rcWork.right - mi.rcWork.left) - w) / 2;
    int y = mi.rcWork.top + ((mi.rcWork.bottom - mi.rcWork.top) - h) / 2;
    UINT show = SW_SHOWNORMAL;
    if (cfg.Window.Place.length == sizeof(WINDOWPLACEMENT))
    {
        RECT r = cfg.Window.Place.rcNormalPosition;
        SalamanderGeneral->MultiMonEnsureRectVisible(&r, TRUE);
        x = r.left;
        y = r.top;
        w = r.right - r.left;
        h = r.bottom - r.top;
        if (cfg.Window.Place.showCmd == SW_SHOWMAXIMIZED)
            show = SW_SHOWMAXIMIZED;
    }
    HWindow = CreateWindowExW(0, GC_FRAME_CLASS, GcStr(IDS_PLUGINNAME).c_str(), WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, x, y, w,
                              h, NULL, NULL, DLLInstance, this);
    if (HWindow == NULL)
        return false;
    SalamanderGeneral->ThemeApplyToTopLevel(HWindow);
    Accel = CreateAcceleratorTableW(GcAccels, _countof(GcAccels));
    ShowWindow(HWindow, show);
    UpdateWindow(HWindow);

    bool opened = false;
    for (const std::wstring& p : openPaths)
    {
        OpenPath(p, true);
        opened = true;
    }
    // FR-013: the tabs of the last session (only when the window opens for a panel's folder, the
    // panel's repository is activated: it was opened last above)
    if (cfg.Options.RestoreTabs)
    {
        std::vector<std::wstring> restore = cfg.OpenTabs;
        for (const std::wstring& t : restore)
        {
            bool mentioned = false;
            for (const std::wstring& p : openPaths)
                if (_wcsicmp(p.c_str(), t.c_str()) == 0)
                    mentioned = true;
            if (!mentioned && GetFileAttributesW(t.c_str()) != INVALID_FILE_ATTRIBUTES)
                PostMessageW(HWindow, WM_GC_OPENPATH, 1, (LPARAM) new std::wstring(L"?restore\n" + t));
        }
    }
    if (!opened)
        Layout();
    return true;
}

// ---------------------------------------------------------------------------
// opening a repository

void CGcFrame::OpenPath(const std::wstring& request, bool interactive)
{
    std::wstring folder = request, focused;
    bool restore = false;
    if (request == L"?open")
    {
        OnCommand(CM_OPENREPO, NULL, 0);
        return;
    }
    if (request == L"?clone")
    {
        OnCommand(CM_CLONE, NULL, 0);
        return;
    }
    if (request.compare(0, 6, L"?init\n") == 0)
    {
        GcInitDialog(this, request.substr(6));
        return;
    }
    if (request.compare(0, 9, L"?restore\n") == 0)
    {
        folder = request.substr(9);
        restore = true;
    }
    size_t nl = folder.find(L'\n');
    if (nl != std::wstring::npos)
    {
        focused = folder.substr(nl + 1);
        folder = folder.substr(0, nl);
    }
    HWND hwnd = HWindow;
    struct CResult
    {
        CGcGitInfo Git;
        CGcDiscoverResult Res = gdrError;
        CGcRepoPaths Paths;
        std::wstring Message;
        std::vector<CSalGitTrustFinding> Findings;
        std::wstring Folder;
    };
    auto res = std::make_shared<CResult>();
    res->Folder = folder;
    Progress(IDS_OP_REFRESH, std::wstring(), -1);
    GcAsync(
        hwnd,
        [res, folder, focused]()
        {
            res->Git = GcDetectGit(false);
            if (res->Git.State != ggsOk)
                return;
            CGcCommandLog log;
            res->Res = GcDiscover(folder, std::wstring(), &res->Paths, &res->Message, &log);
            // FR-008: outside a repository, the focused folder when it is a working tree's root
            if (res->Res == gdrNotRepo && !focused.empty())
            {
                CGcRepoPaths p2;
                std::wstring m2;
                if (GcDiscover(focused, std::wstring(), &p2, &m2, &log) == gdrOk && _wcsicmp(p2.TopLevel.c_str(), focused.c_str()) == 0)
                {
                    res->Res = gdrOk;
                    res->Paths = p2;
                    res->Folder = focused;
                }
            }
            if (res->Res == gdrOk)
            {
                CGcRepoCtx ctx;
                ctx.Top = res->Paths.TopLevel;
                ctx.Log = &log;
                res->Findings = GcTrustScan(ctx, res->Paths);
            }
        },
        [this, res, interactive, restore]()
        {
            EndProgress();
            if (res->Git.State != ggsOk)
            {
                if (!restore && GcNoGitDialog(this, res->Git))
                    OpenPath(res->Folder, interactive); // detected again
                return;
            }
            if (res->Res == gdrOwnership)
            {
                if (restore)
                    return;
                std::wstring safeDir;
                int r = GcOwnershipDialog(this, res->Folder, &safeDir);
                if (r == 1) // trusted permanently
                    OpenPath(res->Folder, interactive);
                else if (r == 2) // this time only
                    GcOpenWithSafeDir(this, res->Folder, safeDir);
                return;
            }
            if (res->Res == gdrNotRepo)
            {
                if (!restore)
                    GcNoRepoDialog(this, res->Folder);
                return;
            }
            if (res->Res != gdrOk)
            {
                if (!restore)
                    ShowError(IDS_OP_REFRESH, GcFormatStr(IDS_E_DISCOVER, res->Folder.c_str(), res->Message.c_str()));
                return;
            }
            GcAddRepoTab(this, res->Paths, std::wstring(), res->Findings, !restore);
        });
}

// ---------------------------------------------------------------------------
// refresh

void CGcFrame::RefreshLater(CGcTabRepo* repo, int ms)
{
    if (repo == nullptr)
        return;
    repo->RefreshPending = true;
    SetTimer(HWindow, 1000 + repo->Id, ms, NULL);
}

void CGcFrame::OnFsChange(int tabId)
{
    for (auto& t : Tabs)
    {
        if (tabId != 0 && t->Id != tabId)
            continue;
        if (t.get() == Repo() && GcConfigGet().Options.AutoRefresh)
            RefreshLater(t.get(), 300);
        else
            t->Stale = true;
    }
    UpdateBanner();
}

void CGcFrame::Refresh(CGcTabRepo* repo, bool history)
{
    if (repo == nullptr)
        return;
    repo->Stale = false;
    repo->RefreshPending = false;
    unsigned gen = ++repo->Generation;
    int id = repo->Id;
    GcDiffWindowsRepoChanged(id); // open diff windows of the tab show the new state too
    struct CData
    {
        CGcRepoState State;
        std::vector<CSalGitRef> Refs;
        std::vector<CSalGitStash> Stashes;
        std::vector<std::string> Remotes;
        CSalGitStatus Status;
        bool StatusOk = false;
        std::wstring RefsErr, StatusErr;
        std::string UserName, UserEmail;
        bool UsesLfs = false;
        std::string HeadOid;
    };
    auto d = std::make_shared<CData>();
    CGcRepoPaths paths = repo->Paths;
    CGcRepoCtx ctx = repo->Ctx();
    bool bare = repo->IsBare();
    GcAsync(
        HWindow,
        [d, paths, ctx, bare]()
        {
            d->State = GcReadRepoState(paths);
            GcReadRefs(ctx, &d->Refs, &d->RefsErr);
            GcReadStashes(ctx, &d->Stashes);
            CGcResult rr = GcRun(ctx.Make({L"remote"}));
            if (rr.Ok())
                for (const std::string& l : SalGitLines(rr.Out))
                    if (!l.empty())
                        d->Remotes.push_back(l);
            if (!bare)
                d->StatusOk = GcReadStatus(ctx, &d->Status, &d->StatusErr);
            d->UserName = GcReadConfigValue(ctx, L"user.name");
            d->UserEmail = GcReadConfigValue(ctx, L"user.email");
            d->UsesLfs = GcUsesLfs(ctx, paths);
            CGcResult r = GcRun(ctx.Make({L"rev-parse", L"--verify", L"--quiet", L"HEAD"}));
            if (r.Ok())
                d->HeadOid = SalGitTrimEol(r.Out);
        },
        [this, d, id, gen, history]()
        {
            CGcTabRepo* repo = TabById(id);
            if (repo == nullptr || repo->Generation != gen)
                return;
            bool refsChanged = repo->Refs.size() != d->Refs.size() || repo->HeadOid != d->HeadOid || !repo->Loaded;
            if (!refsChanged)
                for (size_t i = 0; i < d->Refs.size(); i++)
                    if (d->Refs[i].FullName != repo->Refs[i].FullName || d->Refs[i].Oid != repo->Refs[i].Oid)
                    {
                        refsChanged = true;
                        break;
                    }
            repo->State = d->State;
            repo->Refs = std::move(d->Refs);
            repo->Stashes = std::move(d->Stashes);
            repo->Remotes = std::move(d->Remotes);
            if (d->StatusOk)
            {
                repo->Status = std::move(d->Status);
                repo->StatusValid = true;
            }
            repo->UserName = d->UserName;
            repo->UserEmail = d->UserEmail;
            repo->UsesLfs = d->UsesLfs;
            repo->HeadOid = d->HeadOid;
            repo->Upstreams.clear();
            for (const CSalGitRef& r : repo->Refs)
                if (r.Kind == sgrkLocal && !r.Upstream.empty())
                    repo->Upstreams.push_back({r.FullName, r.Upstream});
            repo->HeadBranch.clear();
            repo->Upstream.clear();
            repo->Ahead = repo->Behind = 0;
            for (const CSalGitRef& r : repo->Refs)
                if (r.IsHead && r.Kind == sgrkLocal)
                {
                    repo->HeadBranch = r.Name;
                    repo->Upstream = r.Upstream;
                    repo->Ahead = r.Ahead;
                    repo->Behind = r.Behind;
                }
            if (repo->HeadBranch.empty() && repo->StatusValid && repo->Status.BranchHead != "(detached)")
                repo->HeadBranch = repo->Status.BranchHead; // unborn branch
            repo->Loaded = true;
            if (repo != Repo())
                return;
            Sidebar.Rebuild();
            RebuildStatusLists();
            UpdateToolbar();
            UpdateStatusBar();
            UpdateBanner();
            UpdateTabs();
            UpdateCommitBar();
            if (history || refsChanged)
                LoadHistory(repo);
            else if (History.ShowWorktreeRow != (repo->StatusValid && !repo->Status.Entries.empty()))
            {
                History.ShowWorktreeRow = repo->StatusValid && !repo->Status.Entries.empty();
                History.List.Reset();
            }
            else
                InvalidateRect(History.List.HWindow, NULL, FALSE);
        });
}

void CGcFrame::LoadHistory(CGcTabRepo* repo)
{
    if (repo == nullptr)
        return;
    unsigned gen = ++repo->HistoryGen;
    int id = repo->Id;
    repo->Commits.clear();
    repo->Graph = std::make_unique<CSalGitGraph>(10);
    repo->HistoryLoading = true;
    repo->HistoryComplete = false;
    repo->HistoryCapped = false;
    repo->HistoryError.clear();
    History.ShowWorktreeRow = repo->StatusValid && !repo->Status.Entries.empty() && !repo->IsBare();
    if (repo == Repo())
    {
        History.List.Reset();
        UpdateStatusBar();
    }
    CGcLogQuery q;
    q.AllBranches = repo->Settings.BranchScope == 0;
    q.ShowRemotes = repo->Settings.ShowRemotes != FALSE;
    q.TopoOrder = repo->Settings.Order == 1;
    q.FirstParent = repo->Settings.FirstParent != FALSE;
    q.ShowTags = repo->Settings.ShowTags != FALSE;
    q.Author = History.AuthorFilter;
    q.Message = History.MessageFilter;
    q.IncludeHead = !repo->HeadOid.empty();
    int cap = GcConfigGet().Options.HistoryCap;
    q.Max = cap > 0 ? cap : 0;
    LoadHistoryMore(repo, q, gen);
}

void CGcFrame::LoadHistoryMore(CGcTabRepo* repo, CGcLogQuery q, unsigned gen)
{
    int id = repo->Id;
    CGcRepoCtx ctx = repo->Ctx();
    HWND hwnd = HWindow;
    auto err = std::make_shared<std::wstring>();
    auto total = std::make_shared<int>(0);
    repo->HistoryLoading = true;
    GcAsync(
        hwnd,
        [ctx, q, hwnd, id, gen, err, total, this]()
        {
            std::vector<CSalGitLogRecord> pending;
            DWORD last = GetTickCount();
            bool first = true;
            auto flush = [&]()
            {
                if (pending.empty())
                    return;
                auto batch = std::make_shared<std::vector<CSalGitLogRecord>>(std::move(pending));
                pending.clear();
                auto* fn = new std::function<void()>([this, batch, id, gen]()
                                                     { AppendHistory(id, gen, *batch); });
                if (!PostMessageW(hwnd, WM_GC_ASYNC, 0, (LPARAM)fn))
                    delete fn;
            };
            GcStreamLog(
                ctx, q,
                [&](std::vector<CSalGitLogRecord>& batch)
                {
                    *total += (int)batch.size();
                    for (auto& r : batch)
                        pending.push_back(std::move(r));
                    DWORD now = GetTickCount();
                    if ((first && pending.size() >= 200) || pending.size() >= 2000 || now - last >= 50)
                    {
                        first = false;
                        last = now;
                        flush();
                    }
                },
                err.get());
            flush();
        },
        [this, id, gen, err, total, q]()
        {
            CGcTabRepo* repo = TabById(id);
            if (repo == nullptr || repo->HistoryGen != gen)
                return;
            repo->HistoryLoading = false;
            repo->HistoryError = GcU8(*err);
            repo->HistoryCapped = q.Max > 0 && *total >= q.Max;
            repo->HistoryComplete = !repo->HistoryCapped;
            repo->Graph->Finish();
            if (repo == Repo())
            {
                History.List.Reset();
                UpdateStatusBar();
                UpdateBanner();
                if (History.List.FocusRow() < 0 && History.List.HWindow != NULL)
                {
                    // the first selection: HEAD's commit (or the worktree row)
                    int row = repo->HeadOid.empty() ? -1 : repo->Graph->RowOf(repo->HeadOid);
                    if (!repo->FocusOid.empty() && repo->Graph->RowOf(repo->FocusOid) >= 0)
                        row = repo->Graph->RowOf(repo->FocusOid);
                    if (row >= 0)
                        History.List.SetFocusRow(History.ListRowOf(row));
                    else if (History.ShowWorktreeRow)
                        History.List.SetFocusRow(0);
                }
                if (!err->empty())
                    ShowError(IDS_OP_LOADHISTORY, *err);
            }
        });
}

void CGcFrame::AppendHistory(int id, unsigned gen, std::vector<CSalGitLogRecord>& batch)
{
    CGcTabRepo* repo = TabById(id);
    if (repo == nullptr || repo->HistoryGen != gen)
        return;
    for (CSalGitLogRecord& r : batch)
    {
        repo->Graph->Add(r.Oid, r.Parents);
        repo->Commits.push_back(std::move(r));
    }
    if (repo == Repo())
    {
        int before = History.List.FocusRow();
        History.List.Reset();
        if (before < 0)
        {
            int row = repo->HeadOid.empty() ? -1 : repo->Graph->RowOf(repo->HeadOid);
            if (!repo->FocusOid.empty() && repo->Graph->RowOf(repo->FocusOid) >= 0)
                row = repo->Graph->RowOf(repo->FocusOid);
            if (row >= 0)
                History.List.SetFocusRow(History.ListRowOf(row));
        }
        UpdateStatusBar();
    }
}

void CGcFrame::LoadMoreHistory()
{
    CGcTabRepo* repo = Repo();
    if (repo == nullptr || repo->HistoryLoading || !repo->HistoryCapped)
        return;
    CGcLogQuery q;
    q.AllBranches = repo->Settings.BranchScope == 0;
    q.ShowRemotes = repo->Settings.ShowRemotes != FALSE;
    q.TopoOrder = repo->Settings.Order == 1;
    q.FirstParent = repo->Settings.FirstParent != FALSE;
    q.ShowTags = repo->Settings.ShowTags != FALSE;
    q.Author = History.AuthorFilter;
    q.Message = History.MessageFilter;
    q.IncludeHead = !repo->HeadOid.empty();
    q.Skip = (int)repo->Commits.size();
    int cap = GcConfigGet().Options.HistoryCap;
    q.Max = cap > 0 ? cap : 0;
    repo->HistoryCapped = false;
    LoadHistoryMore(repo, q, repo->HistoryGen);
}

// ---------------------------------------------------------------------------
// selection in History -> details and changed files

void CGcFrame::SelectCommits()
{
    CGcTabRepo* repo = Repo();
    if (repo == nullptr)
        return;
    std::vector<int> sel = History.List.Selection();
    std::vector<std::string> oids;
    bool worktree = false;
    for (int row : sel)
    {
        int c = History.CommitRow(row);
        if (c < 0)
            worktree = true;
        else if (c < (int)repo->Commits.size())
            oids.push_back(repo->Commits[c].Oid);
    }
    repo->SelOids = oids;
    int focus = History.List.FocusRow();
    int fc = focus >= 0 ? History.CommitRow(focus) : -2;
    if (fc >= 0 && fc < (int)repo->Commits.size())
        repo->FocusOid = repo->Commits[fc].Oid;
    if (worktree && oids.empty())
    {
        ShowWorktreeChanges();
        return;
    }
    if (oids.empty())
    {
        Details.SetCommit(nullptr, GcStr(IDS_D_NOSELECTION));
        Changed.Files.clear();
        Changed.ContextA.clear();
        Changed.ContextB.clear();
        Changed.List.Reset();
        Changed.Header.SetText(1, std::wstring());
        return;
    }
    std::string a, b;
    if (oids.size() >= 2 || (worktree && !oids.empty()))
    {
        // two commits: the files changed between the older and the newer (the list order is
        // newest first); the worktree row with a commit: the commit against the working tree
        if (worktree)
        {
            a = oids.front();
            b.clear();
        }
        else
        {
            b = oids.front();
            a = oids.back();
        }
    }
    else
        b = oids.front();
    Changed.ContextA = a;
    Changed.ContextB = b;
    Changed.Loading = true;
    Changed.Files.clear();
    Changed.List.Reset();
    unsigned gen = ++SelectionGen;
    CGcRepoCtx ctx = repo->Ctx();
    auto rec = std::make_shared<CSalGitShowRecord>();
    auto files = std::make_shared<std::vector<CSalGitChange>>();
    auto ok = std::make_shared<bool>(false);
    bool between = oids.size() >= 2 || worktree;
    std::string showOid = between ? std::string() : b;
    GcAsync(
        HWindow,
        [ctx, rec, files, ok, a, b, showOid]()
        {
            if (!showOid.empty())
                *ok = GcReadShow(ctx, showOid, rec.get());
            GcReadChanges(ctx, a, b, files.get());
        },
        [this, gen, rec, files, ok, a, b, between, worktree]()
        {
            if (gen != SelectionGen)
                return;
            Changed.Loading = false;
            Changed.Files.clear();
            for (const CSalGitChange& c : *files)
            {
                CGcFileItem f;
                f.Path = c.Path;
                f.OrigPath = c.OrigPath;
                f.Status = c.Status;
                Changed.Files.push_back(f);
            }
            Changed.List.Reset();
            Changed.List.SetFocusRow(Changed.Files.empty() ? -1 : 0, false, true);
            Changed.Header.SetText(1, GcFormatStr(IDS_D_FILES, (int)Changed.Files.size()));
            if (between)
            {
                std::wstring sa = GcW(a.substr(0, 7)), sb = worktree ? GcStr(IDS_H_UNCOMMITTED) : GcW(b.substr(0, 7));
                Details.SetCommit(nullptr, GcFormatStr(IDS_D_BETWEEN, sa.c_str(), sb.c_str()));
            }
            else
                Details.SetCommit(*ok ? rec.get() : nullptr, GcStr(IDS_D_NOSELECTION));
        });
}

void CGcFrame::ShowWorktreeChanges()
{
    CGcTabRepo* repo = Repo();
    if (repo == nullptr)
        return;
    ++SelectionGen;
    Changed.ContextA = repo->HeadOid;
    Changed.ContextB.clear();
    Changed.Loading = false;
    Changed.Files.clear();
    for (const CSalGitStatusEntry& e : repo->Status.Entries)
    {
        if (e.Kind == sgskIgnored)
            continue;
        CGcFileItem f;
        f.Path = e.Path;
        f.OrigPath = e.OrigPath;
        f.Index = e.IndexState;
        f.Work = e.WorktreeState;
        f.Conflict = e.Kind == sgskUnmerged;
        f.Status = e.Kind == sgskUntracked ? '?' : f.Conflict ? 'U'
                                                              : (e.WorktreeState != '.' ? e.WorktreeState : e.IndexState);
        Changed.Files.push_back(f);
    }
    Changed.List.Reset();
    Changed.Header.SetText(1, GcFormatStr(IDS_D_FILES, (int)Changed.Files.size()));
    Details.SetCommit(nullptr, GcStr(IDS_D_WORKTREE));
}

void CGcFrame::RebuildStatusLists()
{
    CGcTabRepo* repo = Repo();
    StagedList.Files.clear();
    UnstagedList.Files.clear();
    if (repo != nullptr && repo->StatusValid)
    {
        for (const CSalGitStatusEntry& e : repo->Status.Entries)
        {
            CGcFileItem f;
            f.Path = e.Path;
            f.OrigPath = e.OrigPath;
            f.Index = e.IndexState;
            f.Work = e.WorktreeState;
            f.Submodule = !e.Sub.empty() && e.Sub[0] == 'S';
            if (e.Kind == sgskUnmerged)
            {
                f.Conflict = true;
                f.ConflictKind = e.Conflict;
                f.Status = 'U';
                if (StatusShow == 0 || StatusShow == 1 || StatusShow == 4)
                    UnstagedList.Files.push_back(f);
                continue;
            }
            if (e.Kind == sgskIgnored)
            {
                if (StatusShow == 3 || StatusShow == 4)
                {
                    f.Status = '!';
                    UnstagedList.Files.push_back(f);
                }
                continue;
            }
            if (e.Kind == sgskUntracked)
            {
                if (StatusShow == 0 || StatusShow == 2 || StatusShow == 4)
                {
                    f.Status = '?';
                    UnstagedList.Files.push_back(f);
                }
                continue;
            }
            if (StatusShow == 1 || StatusShow == 2 || StatusShow == 3)
                continue;
            if (e.IndexState != '.')
            {
                CGcFileItem s = f;
                s.Status = e.IndexState;
                s.Staged = true;
                StagedList.Files.push_back(s);
            }
            if (e.WorktreeState != '.')
            {
                CGcFileItem u = f;
                u.Status = e.WorktreeState;
                u.OrigPath.clear();
                UnstagedList.Files.push_back(u);
            }
        }
    }
    auto byPath = [](const CGcFileItem& a, const CGcFileItem& b)
    { return SalNameOrderCompareCI(a.Path.c_str(), (int)a.Path.size(), b.Path.c_str(), (int)b.Path.size()) < 0; };
    std::stable_sort(StagedList.Files.begin(), StagedList.Files.end(), byPath);
    std::stable_sort(UnstagedList.Files.begin(), UnstagedList.Files.end(), byPath);
    StagedList.List.Reset();
    UnstagedList.List.Reset();
    StagedList.Header.SetText(1, GcFormatStr(IDS_S_STAGED, (int)StagedList.Files.size()));
    UnstagedList.Header.SetText(1, GcFormatStr(IDS_S_UNSTAGED, (int)UnstagedList.Files.size()));
    StagedList.Header.SetEnabled(CM_B_UNSTAGEALL_S, !StagedList.Files.empty());
    StagedList.Header.SetEnabled(CM_B_UNSTAGESEL_S, !StagedList.Files.empty());
    UnstagedList.Header.SetEnabled(CM_B_STAGEALL_S, !UnstagedList.Files.empty());
    UnstagedList.Header.SetEnabled(CM_B_STAGESEL_S, !UnstagedList.Files.empty());
    if (repo != nullptr && repo->View == 1 && History.ShowWorktreeRow && History.List.FocusRow() == 0 &&
        History.List.IsSelected(0))
        ShowWorktreeChanges();
}

// ---------------------------------------------------------------------------
// tabs

void CGcFrame::UpdateTabs()
{
    TabStrip.Tabs.clear();
    for (auto& t : Tabs)
    {
        CGcTabItem it;
        it.Title = t->Title();
        it.Tip = t->Paths.TopLevel;
        it.Busy = t->BusyOp != 0 || t->HistoryLoading;
        TabStrip.Tabs.push_back(it);
    }
    TabStrip.Active = Active;
    TabStrip.Relayout();
}

void CGcFrame::ActivateTab(int index)
{
    if (index < 0 || index >= (int)Tabs.size())
        return;
    CGcTabRepo* old = Repo();
    if (old != nullptr)
    {
        // keep the view state of the tab
        WCHAR* buf = nullptr;
        int len = CommitEdit != NULL ? GetWindowTextLengthW(CommitEdit) : 0;
        std::wstring msg(len, L'\0');
        if (len > 0)
            GetWindowTextW(CommitEdit, &msg[0], len + 1);
        (void)buf;
        old->DraftMessage = msg;
        old->Amend = CommitAmend;
    }
    Active = index;
    CGcTabRepo* repo = Repo();
    ++SelectionGen;
    History.List.SetFocusRow(-1, false, false);
    History.List.ClearSelection();
    History.ShowWorktreeRow = repo->StatusValid && !repo->Status.Entries.empty() && !repo->IsBare();
    History.AuthorFilter.clear();
    History.MessageFilter.clear();
    if (CommitEdit != NULL)
        SetWindowTextW(CommitEdit, repo->DraftMessage.c_str());
    CommitAmend = repo->Amend;
    CommitPush = repo->Settings.PushAfterCommit != FALSE;
    CommitSignOff = repo->Settings.SignOff != FALSE;
    CommitNoVerify = false;
    Changed.Files.clear();
    Changed.List.Reset();
    Details.SetCommit(nullptr, GcStr(IDS_D_NOSELECTION));
    History.UpdateFilterBar();
    ApplyView();
    Sidebar.Rebuild();
    RebuildStatusLists();
    History.List.Reset();
    UpdateTabs();
    UpdateToolbar();
    UpdateStatusBar();
    UpdateBanner();
    UpdateTitle();
    UpdateCommitBar();
    if (repo->Stale || !repo->Loaded)
        Refresh(repo, !repo->Loaded);
    else if (!repo->Commits.empty())
    {
        int row = repo->FocusOid.empty() ? -1 : repo->Graph->RowOf(repo->FocusOid);
        if (row >= 0)
            History.List.SetFocusRow(History.ListRowOf(row));
    }
}

void CGcFrame::CloseTab(int index)
{
    if (index < 0 || index >= (int)Tabs.size())
        return;
    CGcTabRepo* t = Tabs[index].get();
    if (t->BusyOp != 0)
    {
        ShowInfo(GcStr(IDS_E_BUSY));
        return;
    }
    t->Cancel->Cancel();
    GcWatchStop(t->Id);
    if (index == Active)
    {
        // the draft of the closing tab is kept on disk
        int len = CommitEdit != NULL ? GetWindowTextLengthW(CommitEdit) : 0;
        std::wstring msg(len, L'\0');
        if (len > 0)
            GetWindowTextW(CommitEdit, &msg[0], len + 1);
        t->DraftMessage = msg;
    }
    GcSaveDraft(t);
    Tabs.erase(Tabs.begin() + index);
    SaveOpenTabs();
    if (Tabs.empty())
    {
        Active = -1;
        UpdateTabs();
        ApplyView();
        UpdateToolbar();
        UpdateStatusBar();
        UpdateBanner();
        UpdateTitle();
        return;
    }
    if (Active >= (int)Tabs.size())
        Active = (int)Tabs.size() - 1;
    else if (index < Active)
        Active--;
    int a = Active;
    Active = -1; // ActivateTab does not save the closed tab's draft into another tab
    ActivateTab(a);
}

void CGcFrame::SaveOpenTabs()
{
    std::vector<std::wstring> tops;
    for (auto& t : Tabs)
        tops.push_back(t->Paths.TopLevel);
    GcConfigChange([&](CGcConfig& c)
                   { c.OpenTabs = tops; });
}

void CGcFrame::OnTabsCommand(int code, int index)
{
    switch (code)
    {
    case GCN_TAB_SELECT:
        if (index != Active)
            ActivateTab(index);
        break;
    case GCN_TAB_CLOSE:
        CloseTab(index);
        break;
    case GCN_TAB_NEW:
        OnCommand(CM_NEWTAB, NULL, 0);
        break;
    case GCN_TAB_CONTEXT:
    {
        HMENU m = CreatePopupMenu();
        GcMenuAdd(m, CM_REFRESH, GcStr(IDS_M_REFRESH));
        GcMenuAdd(m, CM_SHOWINPANEL, GcStr(IDS_M_SHOWINPANEL));
        GcMenuAdd(m, CM_EXPLORER, GcStr(IDS_M_EXPLORER));
        GcMenuAdd(m, CM_TERMINAL, GcStr(IDS_M_TERMINAL));
        GcMenuAddSep(m);
        GcMenuAdd(m, CM_CLOSETAB, GcStr(IDS_M_CLOSETAB));
        POINT pt;
        GetCursorPos(&pt);
        int cmd = GcTrackMenu(m, HWindow, pt.x, pt.y);
        DestroyMenu(m);
        if (cmd != 0)
            OnCommand(cmd, NULL, 0);
        break;
    }
    }
}

// ---------------------------------------------------------------------------
// view switching and layout

void CGcFrame::SetView(int view)
{
    CGcTabRepo* repo = Repo();
    if (repo == nullptr)
        return;
    if (view == 0 && repo->IsBare())
        view = 1;
    repo->View = view;
    repo->Settings.View = view;
    ApplyView();
    Sidebar.List.Invalidate();
    if (view == 0)
        SetFocus(UnstagedList.Files.empty() && !StagedList.Files.empty() ? StagedList.List.HWindow : UnstagedList.List.HWindow);
    else
        SetFocus(History.List.HWindow);
}

void CGcFrame::ApplyView()
{
    CGcTabRepo* repo = Repo();
    bool has = repo != nullptr;
    bool status = has && repo->View == 0;
    bool hist = has && !status;
    auto show = [](HWND h, bool s)
    {
        if (h != NULL)
            ShowWindow(h, s ? SW_SHOWNA : SW_HIDE);
    };
    show(Sidebar.List.HWindow, has && SidebarVisible);
    show(Sidebar.Filter, has && SidebarVisible);
    show(History.FilterBar.HWindow, hist);
    show(History.JumpEdit, hist);
    show(History.AuthorEdit, hist);
    show(History.MessageEdit, hist);
    show(History.List.HWindow, hist);
    show(Changed.Header.HWindow, hist);
    show(Changed.List.HWindow, hist);
    show(Details.HWindow, hist);
    show(StatusFilterBar.HWindow, status);
    show(StagedList.Header.HWindow, status);
    show(StagedList.List.HWindow, status);
    show(UnstagedList.Header.HWindow, status);
    show(UnstagedList.List.HWindow, status);
    show(RulerBand.HWindow, status);
    show(CommitEdit, status);
    show(CommitBar.HWindow, status);
    show(Welcome.HWindow, !has);
    Layout();
}

void CGcFrame::Layout()
{
    if (HWindow == NULL || TabStrip.HWindow == NULL)
        return;
    RECT c;
    GetClientRect(HWindow, &c);
    UINT dpi = Dpi();
    int widthDip = MulDiv(c.right, 96, (int)dpi);
    CSalGitCollapse col = SalGitCollapseFor(widthDip);
    CGcConfig cfg = GcConfigGet();
    Toolbar.Labels = col.ToolbarLabels && cfg.Window.ToolbarLabels;
    Toolbar.FoldRight = !col.RightGroupInline;
    // History columns that hide on narrow windows
    for (CGcColumn& cl : History.List.Columns)
    {
        if (cl.Id == 3)
            cl.Visible = col.ShowAuthor && !History.HiddenColumn(3);
        else if (cl.Id == 2)
            cl.Visible = col.ShowDate && !History.HiddenColumn(2);
        else if (cl.Id == 4)
            cl.Visible = col.ShowCommit && !History.HiddenColumn(4);
    }
    bool sidebar = SidebarVisible && col.Sidebar && Repo() != nullptr;
    if (Sidebar.List.HWindow != NULL)
    {
        ShowWindow(Sidebar.List.HWindow, sidebar ? SW_SHOWNA : SW_HIDE);
        ShowWindow(Sidebar.Filter, sidebar ? SW_SHOWNA : SW_HIDE);
    }
    Splits.clear();
    HDWP dwp = BeginDeferWindowPos(32);
    auto place = [&](HWND h, int x, int y, int w, int hh)
    {
        if (h != NULL)
            dwp = DeferWindowPos(dwp, h, NULL, x, y, (std::max)(0, w), (std::max)(0, hh), SWP_NOZORDER | SWP_NOACTIVATE);
    };
    int y = 0;
    int th = TabStrip.IdealHeight();
    place(TabStrip.HWindow, 0, y, c.right, th);
    y += th;
    int tbh = Toolbar.IdealHeight();
    place(Toolbar.HWindow, 0, y, c.right, tbh);
    y += tbh;
    bool banner = IsWindowVisible(Banner.HWindow) != 0;
    if (banner)
    {
        int bh = GcDip(32, dpi);
        place(Banner.HWindow, 0, y, c.right, bh);
        y += bh;
    }
    int sbh = GcDip(22, dpi);
    int bottom = c.bottom - sbh;
    place(StatusBar.HWindow, 0, bottom, c.right, sbh);
    if (IsWindowVisible(ProgressBar.HWindow))
    {
        int ph = GcDip(32, dpi);
        bottom -= ph;
        place(ProgressBar.HWindow, 0, bottom, c.right, ph);
    }
    int split = GcDip(5, dpi);
    int x = 0;
    if (sidebar)
    {
        int sw = GcDip(SidebarW, dpi);
        sw = (std::max)(GcDip(160, dpi), (std::min)(sw, (int)(c.right * 40 / 100)));
        int fh = GcDip(38, dpi);
        int feh = GcFonts(dpi).NormalH + GcDip(2, dpi);
        place(Sidebar.Filter, GcDip(15, dpi), y + (fh - feh) / 2, sw - GcDip(30, dpi), feh);
        place(Sidebar.List.HWindow, 0, y + fh, sw, bottom - y - fh);
        SidebarFilterRect = {0, y, sw, y + fh};
        Splits.push_back({1, true, {sw, y, sw + split, bottom}});
        x = sw + split;
    }
    else
        SidebarFilterRect = {0, 0, 0, 0};
    MainRect = {x, y, c.right, bottom};
    int mw = c.right - x;
    CGcTabRepo* repo = Repo();
    place(Welcome.HWindow, x, y, mw, bottom - y);
    if (repo != nullptr && repo->View == 1)
    {
        int fbh = GcDip(32, dpi);
        place(History.FilterBar.HWindow, x, y, mw, fbh);
        // the edits of the filter bar sit on the band's placeholders
        RECT jr = History.FilterBar.ItemRect(CM_FIND);
        RECT ar = History.FilterBar.ItemRect(CM_B_FIRST + 900);
        RECT mr = History.FilterBar.ItemRect(CM_B_FIRST + 901);
        // the edits sit inside the frames the band paints for these items (26 DIP high)
        int eh = GcFonts(dpi).NormalH + GcDip(2, dpi);
        int ey = y + (fbh - eh) / 2;
        int ins = GcDip(7, dpi);
        place(History.JumpEdit, x + jr.left + ins, ey, jr.right - jr.left - 2 * ins, eh);
        place(History.AuthorEdit, x + ar.left + ins, ey, ar.right - ar.left - 2 * ins, eh);
        place(History.MessageEdit, x + mr.left + ins, ey, mr.right - mr.left - 2 * ins, eh);
        int hy = y + fbh;
        int avail = bottom - hy;
        int lowerH = avail * LowerRatio / 1000;
        lowerH = (std::max)(GcDip(120, dpi), (std::min)(lowerH, avail - GcDip(120, dpi)));
        if (avail < GcDip(240, dpi))
            lowerH = avail / 2;
        int upperH = avail - lowerH - split;
        place(History.List.HWindow, x, hy, mw, upperH);
        Splits.push_back({2, false, {x, hy + upperH, c.right, hy + upperH + split}});
        int ly = hy + upperH + split;
        int hh = GcDip(30, dpi);
        if (!col.LowerStacked)
        {
            int filesW = mw * FilesRatio / 1000;
            filesW = (std::max)(GcDip(200, dpi), (std::min)(filesW, mw - GcDip(280, dpi)));
            place(Changed.Header.HWindow, x, ly, filesW, hh);
            place(Changed.List.HWindow, x, ly + hh, filesW, bottom - ly - hh);
            Splits.push_back({3, true, {x + filesW, ly, x + filesW + split, bottom}});
            place(Details.HWindow, x + filesW + split, ly, mw - filesW - split, bottom - ly);
        }
        else
        {
            int lh = (bottom - ly) / 2;
            place(Changed.Header.HWindow, x, ly, mw, hh);
            place(Changed.List.HWindow, x, ly + hh, mw, lh - hh);
            place(Details.HWindow, x, ly + lh + split, mw, bottom - ly - lh - split);
            Splits.push_back({6, false, {x, ly + lh, c.right, ly + lh + split}});
        }
    }
    else if (repo != nullptr)
    {
        int fbh = GcDip(32, dpi);
        place(StatusFilterBar.HWindow, x, y, mw, fbh);
        int sy = y + fbh;
        int cbh = GcDip(36, dpi);
        int ch = GcDip(CommitH, dpi);
        int avail = bottom - sy;
        ch = (std::max)(GcDip(80, dpi), (std::min)(ch, avail - GcDip(160, dpi)));
        int listsH = avail - ch - split;
        int hh = GcDip(30, dpi);
        int stagedH = listsH * StatusSplit / 1000;
        stagedH = (std::max)(hh + GcDip(40, dpi), (std::min)(stagedH, listsH - hh - GcDip(40, dpi) - split));
        place(StagedList.Header.HWindow, x, sy, mw, hh);
        place(StagedList.List.HWindow, x, sy + hh, mw, stagedH - hh);
        Splits.push_back({4, false, {x, sy + stagedH, c.right, sy + stagedH + split}});
        int uy = sy + stagedH + split;
        int unstagedH = listsH - stagedH - split;
        place(UnstagedList.Header.HWindow, x, uy, mw, hh);
        place(UnstagedList.List.HWindow, x, uy + hh, mw, unstagedH - hh);
        int cy = uy + unstagedH;
        Splits.push_back({5, false, {x, cy, c.right, cy + split}});
        cy += split;
        int rh = GcDip(16, dpi);
        int pad = GcDip(8, dpi);
        int avatar = GcDip(32, dpi);
        int ex = x + pad + avatar + pad;
        place(RulerBand.HWindow, ex, cy, c.right - ex - pad, rh);
        place(CommitEdit, ex, cy + rh, c.right - ex - pad, ch - rh - cbh);
        place(CommitBar.HWindow, x, cy + ch - cbh, mw, cbh);
        CommitAvatarRect = {x + pad, cy + rh, x + pad + avatar, cy + rh + avatar};
        CommitBoxRect = {x, cy, c.right, cy + ch - cbh};
    }
    EndDeferWindowPos(dwp);
    InvalidateRect(HWindow, NULL, FALSE);
}

int CGcFrame::SplitAt(POINT p) const
{
    for (size_t i = 0; i < Splits.size(); i++)
        if (PtInRect(&Splits[i].Bar, p))
            return (int)i;
    return -1;
}

void CGcFrame::PaintSplitters(HDC dc)
{
    const CGcPalette& p = GcPal();
    RECT c;
    GetClientRect(HWindow, &c);
    GcFill(dc, c, p.BgChrome);
    for (const CGcSplit& s : Splits)
    {
        GcFill(dc, s.Bar, s.Id == 1 ? p.BgSidebar : p.BgChrome);
        if (s.Vertical)
            GcVLine(dc, (s.Bar.left + s.Bar.right) / 2, s.Bar.top, s.Bar.bottom, p.Line);
        else
            GcHLine(dc, s.Bar.left, s.Bar.right, (s.Bar.top + s.Bar.bottom) / 2, p.Line);
    }
    if (SidebarFilterRect.right > 0)
    {
        // the sidebar's filter field: a framed input like the filter bar's
        GcFill(dc, SidebarFilterRect, p.BgSidebar);
        UINT dpi = Dpi();
        int h = GcDip(26, dpi);
        RECT box = {SidebarFilterRect.left + GcDip(8, dpi), (SidebarFilterRect.top + SidebarFilterRect.bottom - h) / 2,
                    SidebarFilterRect.right - GcDip(8, dpi), (SidebarFilterRect.top + SidebarFilterRect.bottom - h) / 2 + h};
        GcRoundRect(dc, box, GcDip(4, dpi), p.BgInput, p.Line, true);
    }
    CGcTabRepo* repo = Repo();
    if (repo != nullptr && repo->View == 0 && CommitBoxRect.right > CommitBoxRect.left)
    {
        GcFill(dc, CommitBoxRect, p.BgContent);
        std::wstring name = GcW(repo->UserName);
        if (!name.empty())
            GcDrawAvatar(dc, CommitAvatarRect.left, CommitAvatarRect.top, CommitAvatarRect.right - CommitAvatarRect.left, name,
                         repo->UserEmail);
        else
            GcRoundRect(dc, CommitAvatarRect, (CommitAvatarRect.right - CommitAvatarRect.left) / 2, p.Line, p.Line, false);
    }
}

// ---------------------------------------------------------------------------
// title, status bar, banner, progress

void CGcFrame::UpdateTitle()
{
    CGcTabRepo* repo = Repo();
    std::wstring t = repo != nullptr ? repo->Title() + L" \x2014 " + GcStr(IDS_PLUGINNAME) : GcStr(IDS_PLUGINNAME);
    SplSetWindowTitleW(HWindow, t.c_str());
}

void CGcFrame::UpdateStatusBar()
{
    CGcTabRepo* repo = Repo();
    std::vector<CGcBandItem> items;
    const CGcPalette& p = GcPal();
    if (repo != nullptr)
    {
        CGcBandItem br;
        br.Kind = gbiLabel;
        br.IconId = IDR_GCI_BRANCH;
        br.Bold = true;
        if (!repo->HeadBranch.empty())
        {
            std::wstring t = GcW(repo->HeadBranch);
            if (repo->HeadOid.empty())
                t = GcFormatStr(IDS_ST_UNBORN, t.c_str());
            br.Text = t;
        }
        else
            br.Text = GcFormatStr(IDS_ST_DETACHED, GcW(repo->HeadOid.substr(0, 7)).c_str());
        items.push_back(br);
        if (!repo->Upstream.empty() && (repo->Ahead > 0 || repo->Behind > 0))
        {
            CGcBandItem ab;
            ab.Kind = gbiCounter;
            ab.Text = L"\x2191" + std::to_wstring(repo->Ahead) + L" \x2193" + std::to_wstring(repo->Behind);
            items.push_back(ab);
        }
        CGcBandItem sep;
        sep.Kind = gbiSeparator;
        items.push_back(sep);
        CGcBandItem n;
        n.Kind = gbiCounter;
        int cnt = (int)repo->Commits.size();
        n.Text = repo->HistoryLoading  ? GcStr(IDS_H_LOADING)
                 : repo->HistoryCapped ? GcFormatStr(IDS_ST_COMMITSMORE, cnt)
                                       : GcFormatStr(IDS_ST_COMMITS, cnt);
        items.push_back(n);
        if (repo->HistoryCapped && !repo->HistoryLoading)
        {
            CGcBandItem more;
            more.Kind = gbiLink;
            more.Id = CM_B_LOADMORE;
            more.Text = GcStr(IDS_L_LOADMORE);
            items.push_back(more);
        }
    }
    CGcBandItem sp;
    sp.Kind = gbiSpacer;
    items.push_back(sp);
    CGcGitInfo g = GcDetectGitCached();
    if (g.State == ggsOk)
    {
        CGcBandItem gi;
        gi.Kind = gbiCounter;
        gi.Text = GcFormatStr(IDS_ST_GIT, GcW(g.Version.Text).c_str());
        items.push_back(gi);
        CGcBandItem s2;
        s2.Kind = gbiSeparator;
        items.push_back(s2);
        CGcBandItem li;
        li.Kind = gbiCounter;
        li.Text = g.Lfs.Valid ? GcFormatStr(IDS_ST_LFS, GcW(g.Lfs.Text).c_str()) : GcStr(IDS_ST_NOLFS);
        items.push_back(li);
        CGcBandItem s3;
        s3.Kind = gbiSeparator;
        items.push_back(s3);
    }
    CGcBandItem op;
    op.Kind = gbiCounter;
    op.Text = repo != nullptr && repo->BusyOp != 0 ? GcFormatStr(IDS_ST_RUNNING, GcStr(repo->BusyOp).c_str()) : GcStr(IDS_ST_IDLE);
    op.MinWidthDip = 60;
    items.push_back(op);
    StatusBar.BottomLine = false;
    StatusBar.TopLine = true;
    StatusBar.SetItems(items);
    (void)p;
}

void CGcFrame::UpdateBanner()
{
    CGcTabRepo* repo = Repo();
    std::vector<CGcBandItem> items;
    int kind = -1;
    std::wstring text;
    std::vector<std::pair<int, int>> buttons; // command, text id
    std::wstring key;
    if (repo != nullptr)
    {
        const CGcRepoState& s = repo->State;
        CGcGitInfo g = GcDetectGitCached();
        if (s.Rebase)
        {
            kind = gbkWarning;
            text = GcFormatStr(IDS_B_REBASE, s.RebaseStep, s.RebaseTotal);
            buttons = {{CM_CONTINUE, IDS_B_CONTINUE}, {CM_SKIP, IDS_B_SKIP}, {CM_ABORT, IDS_B_ABORT}};
        }
        else if (s.Merge || s.CherryPick || s.Revert)
        {
            kind = gbkWarning;
            text = GcStr(s.Merge ? IDS_B_MERGE : s.CherryPick ? IDS_B_CHERRYPICK
                                                              : IDS_B_REVERT);
            buttons = {{CM_CONTINUE, IDS_B_CONTINUE}, {CM_ABORT, IDS_B_ABORT}};
        }
        else if (repo->Stale)
        {
            kind = gbkInfo;
            text = GcStr(IDS_B_STALE);
            buttons = {{CM_REFRESH, IDS_TB_REFRESH}};
        }
        else if (repo->Loaded && repo->HeadBranch.empty() && !repo->HeadOid.empty())
        {
            key = L"detached";
            kind = gbkWarning;
            text = GcFormatStr(IDS_B_DETACHED, GcW(repo->HeadOid.substr(0, 7)).c_str());
            buttons = {{CM_B_CREATEBRANCH, IDS_B_CREATEBRANCH}};
        }
        else if (repo->UsesLfs && !g.Lfs.Valid && g.State == ggsOk)
        {
            key = L"lfs";
            kind = gbkError;
            text = GcStr(IDS_B_LFSMISSING);
        }
        else if (g.BelowSecurityFloor())
        {
            key = L"floor";
            kind = gbkWarning;
            text = GcFormatStr(IDS_B_BELOWFLOOR, GcW(g.Version.Text).c_str());
        }
        else if (repo->Untrusted)
        {
            key = L"untrusted";
            kind = gbkInfo;
            text = GcStr(IDS_B_UNTRUSTED);
        }
        else if (!repo->Paths.SuperProject.empty())
        {
            key = L"submodule";
            kind = gbkInfo;
            text = GcFormatStr(IDS_B_SUBMODULE, repo->Paths.SuperProject.c_str());
            buttons = {{CM_OPENCONTAINING, IDS_B_OPENCONTAINING}};
        }
        else if (repo->Paths.Shallow)
        {
            key = L"shallow";
            kind = gbkInfo;
            text = GcStr(IDS_B_SHALLOW);
        }
        else if (repo->IsBare())
        {
            key = L"bare";
            kind = gbkInfo;
            text = GcStr(IDS_B_BARE);
        }
        else if (!s.CommitGraph && repo->HistoryCapped)
        {
            key = L"commitgraph";
            kind = gbkInfo;
            text = GcStr(IDS_B_COMMITGRAPH);
            buttons = {{CM_B_OPTIMIZE, IDS_B_OPTIMIZE}};
        }
        if (!key.empty())
            for (const std::wstring& k : repo->Banners)
                if (k == key)
                    kind = -1;
    }
    bool visible = kind >= 0;
    if (visible)
    {
        const CGcPalette& p = GcPal();
        CGcBandItem icon;
        icon.Kind = gbiIcon;
        icon.IconId = kind == gbkError ? IDR_GCI_ERROR : kind == gbkWarning ? IDR_GCI_WARNING
                                                                            : IDR_GCI_INFO;
        items.push_back(icon);
        CGcBandItem t;
        t.Kind = gbiLabel;
        t.Text = text;
        t.Tooltip = text;
        items.push_back(t);
        CGcBandItem sp;
        sp.Kind = gbiSpacer;
        items.push_back(sp);
        for (auto& b : buttons)
        {
            CGcBandItem bi;
            bi.Kind = gbiButton;
            bi.Id = b.first;
            bi.Text = GcStr(b.second);
            items.push_back(bi);
        }
        if (!key.empty())
        {
            CGcBandItem d;
            d.Kind = gbiButton;
            d.Id = CM_B_DISMISS;
            d.IconId = IDR_GCI_CLOSE;
            d.Tooltip = GcStr(IDS_B_DISMISS);
            items.push_back(d);
        }
        Banner.Bg = p.BannerBg[kind];
        Banner.Fg = p.BannerText;
        BannerKey = key;
        Banner.SetItems(items);
    }
    bool was = IsWindowVisible(Banner.HWindow) != 0;
    ShowWindow(Banner.HWindow, visible ? SW_SHOWNA : SW_HIDE);
    if (was != visible)
        Layout();
}

void CGcFrame::Progress(int opId, const std::wstring& text, int percent)
{
    std::vector<CGcBandItem> items;
    CGcBandItem t;
    t.Kind = gbiLabel;
    std::wstring s = GcFormatStr(IDS_ST_RUNNING, GcStr(opId).c_str());
    if (!text.empty())
        s += L"  " + text;
    if (percent >= 0)
        s += L"  " + std::to_wstring(percent) + L" %";
    t.Text = s;
    items.push_back(t);
    CGcBandItem sp;
    sp.Kind = gbiSpacer;
    items.push_back(sp);
    CGcTabRepo* repo = Repo();
    if ((repo != nullptr && repo->OpCancel) || CloneCancel)
    {
        CGcBandItem c;
        c.Kind = gbiButton;
        c.Id = CM_B_CANCEL;
        c.Text = GcStr(IDS_P_CANCEL);
        items.push_back(c);
    }
    ProgressBar.Bg = CLR_INVALID;
    ProgressBar.Fg = CLR_INVALID;
    ProgressBar.TopLine = true;
    ProgressBar.SetItems(items);
    ErrorShown = false;
    ProgressPercent = percent;
    if (!IsWindowVisible(ProgressBar.HWindow))
    {
        ShowWindow(ProgressBar.HWindow, SW_SHOWNA);
        Layout();
    }
}

void CGcFrame::EndProgress()
{
    if (ErrorShown)
        return;
    if (IsWindowVisible(ProgressBar.HWindow))
    {
        ShowWindow(ProgressBar.HWindow, SW_HIDE);
        Layout();
    }
}

void CGcFrame::ShowError(int opId, const std::wstring& message)
{
    const CGcPalette& p = GcPal();
    std::wstring first = message;
    size_t nl = first.find_first_of(L"\r\n");
    if (nl != std::wstring::npos)
        first = first.substr(0, nl);
    ErrorText = message;
    std::vector<CGcBandItem> items;
    CGcBandItem icon;
    icon.Kind = gbiIcon;
    icon.IconId = IDR_GCI_ERROR;
    items.push_back(icon);
    CGcBandItem t;
    t.Kind = gbiLabel;
    t.Text = GcFormatStr(IDS_P_FAILED, GcStr(opId).c_str()) + L"  " + first;
    t.Tooltip = message;
    items.push_back(t);
    CGcBandItem sp;
    sp.Kind = gbiSpacer;
    items.push_back(sp);
    CGcBandItem d;
    d.Kind = gbiButton;
    d.Id = CM_B_DETAILS;
    d.Text = GcStr(IDS_P_DETAILS);
    items.push_back(d);
    CGcBandItem cp;
    cp.Kind = gbiButton;
    cp.Id = CM_B_COPYERROR;
    cp.Text = GcStr(IDS_P_COPY);
    items.push_back(cp);
    CGcBandItem cl;
    cl.Kind = gbiButton;
    cl.Id = CM_B_CLOSEPANEL;
    cl.IconId = IDR_GCI_CLOSE;
    cl.Tooltip = GcStr(IDS_P_CLOSE);
    items.push_back(cl);
    ProgressBar.Bg = p.BannerBg[gbkError];
    ProgressBar.Fg = p.BannerText;
    ProgressBar.SetItems(items);
    ErrorShown = true;
    if (!IsWindowVisible(ProgressBar.HWindow))
    {
        ShowWindow(ProgressBar.HWindow, SW_SHOWNA);
        Layout();
    }
    MessageBeep(MB_ICONEXCLAMATION);
}

void CGcFrame::ShowInfo(const std::wstring& message)
{
    Box(message, MB_OK | MB_ICONINFORMATION);
}

int CGcFrame::Box(const std::wstring& text, UINT type)
{
    CGcModalScope modal;
    return SalamanderGeneral->SalMessageBox(HWindow, GcU8(text).c_str(), GcU8(GcStr(IDS_PLUGINNAME)).c_str(), type);
}

bool CGcFrame::BeginOp(CGcTabRepo* repo, int opId)
{
    if (repo == nullptr)
        return false;
    if (repo->BusyOp != 0)
    {
        ShowInfo(GcStr(IDS_E_BUSY));
        return false;
    }
    repo->BusyOp = opId;
    repo->OpCancel = std::make_shared<CGcCancel>();
    GcWatchSuppress(repo->Id, true);
    if (repo == Repo())
    {
        Progress(opId, std::wstring(), -1);
        UpdateToolbar();
        UpdateStatusBar();
        UpdateTabs();
    }
    return true;
}

void CGcFrame::EndOp(CGcTabRepo* repo)
{
    if (repo == nullptr)
        return;
    repo->BusyOp = 0;
    repo->OpCancel.reset();
    GcWatchSuppress(repo->Id, false);
    if (repo == Repo())
    {
        EndProgress();
        UpdateToolbar();
        UpdateStatusBar();
        UpdateTabs();
    }
    if (ClosePending && !AnyBusy())
        PostMessageW(HWindow, WM_CLOSE, 0, 0);
}

bool CGcFrame::AnyBusy() const
{
    for (auto& t : Tabs)
        if (t->BusyOp != 0)
            return true;
    return false;
}

void CGcFrame::RunOpSeq(int opId, std::vector<std::vector<std::wstring>> cmds, CGcClass cls, std::function<void(const CGcResult&)> after)
{
    CGcTabRepo* repo = Repo();
    if (!BeginOp(repo, opId))
        return;
    int id = repo->Id;
    CGcRepoCtx ctx = repo->Ctx();
    std::shared_ptr<CGcCancel> cancel = repo->OpCancel;
    auto res = std::make_shared<CGcResult>();
    HWND hwnd = HWindow;
    GcAsync(
        HWindow,
        [ctx, cmds, cls, cancel, res, hwnd, id, this]()
        {
            for (const auto& args : cmds)
            {
                CGcRun run = ctx.Make(args, cls);
                run.Cancel = cls == gccWrite ? nullptr : cancel.get();
                run.OnProgress = [hwnd, id, this](const std::string& line)
                {
                    CSalGitProgress p = SalGitParseProgress(line);
                    if (!p.Valid)
                        return;
                    std::wstring text = GcW(p.Phase);
                    int pct = p.Percent;
                    auto* fn = new std::function<void()>([this, id, text, pct]()
                                                         {
                        CGcTabRepo* r = TabById(id);
                        if (r != nullptr && r->BusyOp != 0 && r == Repo())
                            Progress(r->BusyOp, text, pct); });
                    if (!PostMessageW(hwnd, WM_GC_ASYNC, 0, (LPARAM)fn))
                        delete fn;
                };
                *res = GcRun(run);
                if (!res->Ok())
                    break;
            }
        },
        [this, id, opId, res, after]()
        {
            CGcTabRepo* repo = TabById(id);
            if (repo == nullptr)
                return;
            EndOp(repo);
            if (res->Cancelled)
                ShowInfo(GcFormatStr(IDS_P_CANCELLED, GcStr(opId).c_str()));
            else if (!res->Ok() && !after)
                ShowError(opId, res->Message());
            if (after)
                after(*res);
            GcPostMainRequest(gmrPanelRefresh, repo->Paths.TopLevel);
            Refresh(repo, false);
        });
}

void CGcFrame::RunOp(int opId, std::vector<std::wstring> args, CGcClass cls, std::function<void(const CGcResult&)> after,
                     std::string stdinData, bool hasStdin)
{
    if (!hasStdin)
    {
        RunOpSeq(opId, {args}, cls, after);
        return;
    }
    CGcTabRepo* repo = Repo();
    if (!BeginOp(repo, opId))
        return;
    int id = repo->Id;
    CGcRepoCtx ctx = repo->Ctx();
    auto res = std::make_shared<CGcResult>();
    GcAsync(
        HWindow,
        [ctx, args, cls, res, stdinData]()
        {
            CGcRun run = ctx.Make(args, cls);
            run.HasStdin = true;
            run.Stdin = stdinData;
            *res = GcRun(run);
        },
        [this, id, opId, res, after]()
        {
            CGcTabRepo* repo = TabById(id);
            if (repo == nullptr)
                return;
            EndOp(repo);
            if (!res->Ok() && !after)
                ShowError(opId, res->Message());
            if (after)
                after(*res);
            GcPostMainRequest(gmrPanelRefresh, repo->Paths.TopLevel);
            Refresh(repo, false);
        });
}

std::wstring CGcFrame::AbsPath(const std::string& relU8) const
{
    const CGcTabRepo* repo = const_cast<CGcFrame*>(this)->Repo();
    if (repo == nullptr)
        return std::wstring();
    std::wstring rel = GcW(SalGitToWindowsPath(relU8));
    std::wstring top = repo->Paths.TopLevel;
    if (!top.empty() && top.back() != L'\\')
        top += L'\\';
    return top + rel;
}

void CGcFrame::NavigateTo(const std::string& oid, bool record)
{
    CGcTabRepo* repo = Repo();
    if (repo == nullptr)
        return;
    int row = repo->Graph->RowOf(oid);
    if (row < 0)
    {
        // not loaded yet: load more when the history was capped
        if (repo->HistoryCapped)
        {
            repo->FocusOid = oid;
            LoadMoreHistory();
        }
        return;
    }
    if (record && !repo->FocusOid.empty() && repo->FocusOid != oid)
    {
        repo->NavBack.push_back(repo->FocusOid);
        repo->NavForward.clear();
    }
    SetView(1);
    History.List.SetFocusRow(History.ListRowOf(row));
}

void CGcFrame::FocusNextPane(bool back)
{
    std::vector<HWND> panes;
    CGcTabRepo* repo = Repo();
    if (repo == nullptr)
        return;
    if (IsWindowVisible(Sidebar.List.HWindow))
        panes.push_back(Sidebar.List.HWindow);
    if (repo->View == 1)
    {
        panes.push_back(History.List.HWindow);
        panes.push_back(Changed.List.HWindow);
        panes.push_back(Details.Message);
    }
    else
    {
        panes.push_back(StagedList.List.HWindow);
        panes.push_back(UnstagedList.List.HWindow);
        panes.push_back(CommitEdit);
    }
    HWND f = GetFocus();
    int cur = -1;
    for (size_t i = 0; i < panes.size(); i++)
        if (panes[i] == f || IsChild(panes[i], f))
            cur = (int)i;
    int n = (int)panes.size();
    int next = cur < 0 ? 0 : (cur + (back ? n - 1 : 1)) % n;
    SetFocus(panes[next]);
}

// ---------------------------------------------------------------------------
// window procedure

LRESULT CGcFrame::WndProc(UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_CREATE:
        CreateChildren();
        BuildMenu();
        return 0;
    case WM_GC_ASYNC:
    {
        auto* fn = (std::function<void()>*)lParam;
        if (fn != nullptr)
        {
            (*fn)();
            delete fn;
        }
        return 0;
    }
    case WM_GC_OPENPATH:
    {
        std::wstring* p = (std::wstring*)lParam;
        if (p != nullptr)
        {
            OpenPath(*p, wParam == 0);
            delete p;
        }
        return 0;
    }
    case WM_GC_THEMECHANGED:
        OnThemeChanged();
        return 0;
    case WM_GC_FSCHANGE:
        OnFsChange((int)wParam);
        return 0;
    case WM_GC_HISTORYCLEARED:
        BuildMenu();
        return 0;
    case WM_GC_CLOSEALL:
        Unattended = wParam != 0;
        if (CloneCancel)
            CloneCancel->Cancel();
        for (auto& t : Tabs)
        {
            t->Cancel->Cancel();
            if (t->OpCancel)
                t->OpCancel->Cancel();
        }
        DestroyWindow(HWindow);
        return 0;
    case WM_TIMER:
        if (wParam == 2)
        {
            KillTimer(HWindow, 2);
            ApplyHistoryFilters();
        }
        else if (wParam >= 1000)
        {
            KillTimer(HWindow, wParam);
            CGcTabRepo* t = TabById((int)wParam - 1000);
            if (t != nullptr && t->RefreshPending)
            {
                if (t->BusyOp != 0)
                    RefreshLater(t, 500);
                else if (t == Repo())
                    Refresh(t, false);
                else
                    t->Stale = true;
            }
        }
        return 0;
    case WM_COMMAND:
        if ((HWND)lParam == TabStrip.HWindow && lParam != 0)
        {
            OnTabsCommand(HIWORD(wParam), LOWORD(wParam));
            return 0;
        }
        if (HIWORD(wParam) == EN_CHANGE || HIWORD(wParam) == EN_KILLFOCUS || HIWORD(wParam) == EN_SETFOCUS)
        {
            OnEditNotify(LOWORD(wParam), HIWORD(wParam), (HWND)lParam);
            return 0;
        }
        OnCommand(LOWORD(wParam), (HWND)lParam, HIWORD(wParam));
        return 0;
    case WM_INITMENUPOPUP:
        UpdateMenu((HMENU)wParam);
        break;
    case WM_SIZE:
        Layout();
        return 0;
    case WM_GETMINMAXINFO:
    {
        MINMAXINFO* mm = (MINMAXINFO*)lParam;
        UINT dpi = Dpi();
        mm->ptMinTrackSize.x = GcDip(720, dpi);
        mm->ptMinTrackSize.y = GcDip(480, dpi);
        return 0;
    }
    case WM_DPICHANGED:
    {
        RECT* r = (RECT*)lParam;
        SetWindowPos(HWindow, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        OnDpiChanged();
        return 0;
    }
    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(HWindow, &ps);
        RECT c;
        GetClientRect(HWindow, &c);
        {
            CGcBuffer buf(HWindow, dc, c);
            PaintSplitters(buf.DC());
        }
        EndPaint(HWindow, &ps);
        return 0;
    }
    case WM_SETCURSOR:
    {
        POINT pt;
        GetCursorPos(&pt);
        ScreenToClient(HWindow, &pt);
        int s = (HWND)wParam == HWindow ? SplitAt(pt) : -1;
        if (s >= 0)
        {
            SetCursor(LoadCursor(NULL, Splits[s].Vertical ? IDC_SIZEWE : IDC_SIZENS));
            return TRUE;
        }
        break;
    }
    case WM_LBUTTONDOWN:
    {
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        int s = SplitAt(pt);
        if (s >= 0)
        {
            DragSplit = Splits[s].Id;
            DragStart = pt;
            DragStartValue = DragSplit == 1 ? SidebarW : DragSplit == 2 ? LowerRatio
                                                     : DragSplit == 3   ? FilesRatio
                                                     : DragSplit == 4   ? StatusSplit
                                                                        : CommitH;
            SetCapture(HWindow);
        }
        else if (PtInRect(&CommitAvatarRect, pt))
            OnCommand(CM_B_IDENTITY, NULL, 0);
        return 0;
    }
    case WM_LBUTTONDBLCLK:
    {
        // a double-click on a splitter restores its default
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        int s = SplitAt(pt);
        if (s >= 0)
        {
            switch (Splits[s].Id)
            {
            case 1:
                SidebarW = 220;
                break;
            case 2:
                LowerRatio = 400;
                break;
            case 3:
                FilesRatio = 400;
                break;
            case 4:
                StatusSplit = 500;
                break;
            case 5:
                CommitH = 150;
                break;
            }
            Layout();
        }
        return 0;
    }
    case WM_MOUSEMOVE:
        if (DragSplit >= 0 && GetCapture() == HWindow)
        {
            POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            UINT dpi = Dpi();
            int dx = MulDiv(pt.x - DragStart.x, 96, (int)dpi), dy = pt.y - DragStart.y;
            int mh = MainRect.bottom - MainRect.top, mw = MainRect.right - MainRect.left;
            switch (DragSplit)
            {
            case 1:
                SidebarW = (std::max)(120, DragStartValue + dx);
                break;
            case 2:
                if (mh > 0)
                    LowerRatio = (std::max)(100, (std::min)(900, DragStartValue - dy * 1000 / mh));
                break;
            case 3:
                if (mw > 0)
                    FilesRatio = (std::max)(100, (std::min)(900, (int)(DragStartValue + (pt.x - DragStart.x) * 1000 / mw)));
                break;
            case 4:
                if (mh > 0)
                    StatusSplit = (std::max)(100, (std::min)(900, DragStartValue + dy * 1000 / mh));
                break;
            case 5:
                CommitH = (std::max)(80, DragStartValue - MulDiv(dy, 96, (int)dpi));
                break;
            }
            Layout();
            UpdateWindow(HWindow);
        }
        return 0;
    case WM_LBUTTONUP:
        if (DragSplit >= 0)
        {
            DragSplit = -1;
            ReleaseCapture();
            SaveWindowState();
        }
        return 0;
    case WM_CTLCOLOREDIT:
        return GcCtlColor((HDC)wParam, true);
    case WM_CTLCOLORSTATIC:
        return GcCtlColor((HDC)wParam, (HWND)lParam != Details.Message);
    case WM_CONTEXTMENU:
        if ((HWND)wParam == Toolbar.HWindow)
        {
            ContextMenuToolbar({GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)});
            return 0;
        }
        break;
    case WM_ACTIVATE:
        if (LOWORD(wParam) != WA_INACTIVE)
        {
            CGcTabRepo* r = Repo();
            if (r != nullptr && r->Stale && GcConfigGet().Options.AutoRefresh && r->BusyOp == 0)
                Refresh(r, false);
            if (LastFocus != NULL && IsWindow(LastFocus))
                SetFocus(LastFocus);
        }
        else
            LastFocus = GetFocus();
        return 0;
    case WM_SETTINGCHANGE:
    case WM_SYSCOLORCHANGE:
    case WM_THEMECHANGED:
        PostMessageW(HWindow, WM_GC_THEMECHANGED, 0, 0);
        break;
    case WM_CLOSE:
        if (!CanClose(true))
            return 0;
        if (GcModalDepth > 0)
        {
            PostMessageW(HWindow, WM_CLOSE, 0, 0); // rule of 143: never inside a menu or a box
            return 0;
        }
        DestroyWindow(HWindow);
        return 0;
    case WM_DESTROY:
    {
        if (CloneCancel)
            CloneCancel->Cancel();
        SaveWindowState();
        for (auto& t : Tabs)
        {
            if (t->Id == ActiveId())
            {
                int len = CommitEdit != NULL ? GetWindowTextLengthW(CommitEdit) : 0;
                std::wstring m(len, L'\0');
                if (len > 0)
                    GetWindowTextW(CommitEdit, &m[0], len + 1);
                t->DraftMessage = m;
            }
            GcSaveDraft(t.get());
            t->Cancel->Cancel();
            GcWatchStop(t->Id);
        }
        SaveOpenTabs();
        GcLogWindowClose();
        if (MenuBar != NULL && GcPal().Dark())
            GcDarkMenuRelease(MenuBar);
        PostQuitMessage(0);
        return 0;
    }
    }
    return CGcWnd::WndProc(msg, wParam, lParam);
}

int CGcFrame::ActiveId()
{
    CGcTabRepo* r = Repo();
    return r != nullptr ? r->Id : 0;
}

bool CGcFrame::CanClose(bool ask)
{
    if (!AnyBusy())
        return true;
    if (!ask)
        return false;
    if (Box(GcStr(IDS_Q_CLOSEBUSY), MB_YESNO | MB_ICONQUESTION) == IDYES)
        ClosePending = true;
    return false;
}

void CGcFrame::SaveWindowState()
{
    WINDOWPLACEMENT wp = {sizeof(wp)};
    GetWindowPlacement(HWindow, &wp);
    int sw = SidebarW, lr = LowerRatio, fr = FilesRatio, ss = StatusSplit, ch = CommitH;
    bool sv = SidebarVisible;
    std::string cols = History.SaveColumns();
    GcConfigChange([&](CGcConfig& c)
                   {
        c.Window.Place = wp;
        c.Window.SidebarWidth = sw;
        c.Window.LowerRatio = lr;
        c.Window.FilesRatio = fr;
        c.Window.StatusSplit = ss;
        c.Window.CommitBoxHeight = ch;
        c.Window.SidebarVisible = sv;
        c.Window.Columns = cols; });
    for (auto& t : Tabs)
        GcRepoTouch(t->Settings);
}

void CGcFrame::OnThemeChanged()
{
    GcPaletteRebuild();
    bool dark = GcPal().Dark();
    Sidebar.Bg = GcPal().BgSidebar;
    SalamanderGeneral->ThemeApplyToTopLevel(HWindow);
    HWND kids[] = {Sidebar.List.HWindow, History.List.HWindow, Changed.List.HWindow, StagedList.List.HWindow,
                   UnstagedList.List.HWindow, CommitEdit, Details.Message, Sidebar.Filter, History.JumpEdit,
                   History.AuthorEdit, History.MessageEdit};
    for (HWND h : kids)
        if (h != NULL)
            SetWindowTheme(h, dark ? L"DarkMode_Explorer" : L"Explorer", NULL);
    BuildMenu();
    UpdateBanner();
    UpdateStatusBar();
    UpdateCommitBar();
    History.UpdateFilterBar();
    RedrawWindow(HWindow, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_ERASE | RDW_FRAME);
    GcDiffWindowsThemeChanged();
}

void CGcFrame::OnDpiChanged()
{
    UINT dpi = Dpi();
    const CGcFonts& f = GcFonts(dpi);
    HWND edits[] = {CommitEdit, Details.Message, Sidebar.Filter, History.JumpEdit, History.AuthorEdit, History.MessageEdit};
    for (HWND h : edits)
        if (h != NULL)
            SendMessageW(h, WM_SETFONT, (WPARAM)(h == CommitEdit ? f.Mono : f.Normal), TRUE);
    if (MenuBar != NULL && GcPal().Dark())
    {
        GcDarkMenuRemeasure(MenuBar);
        DrawMenuBar(HWindow);
    }
    History.UpdateFilterBar();
    Layout();
}
