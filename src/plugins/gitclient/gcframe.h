// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcframe.h - the Git window (research D1: one thread per window; workers for Git; results
// posted back), its repository tabs and the views (contracts/ui-layout.md): sidebar, History
// (filter bar, graph list, changed files, commit details), File Status (staged / unstaged lists,
// commit box), banners, progress / error panel and status bar.

#pragma once

#include "gcwidgets.h"
#include "gcgit.h"
#include "gcconfig.h"
#include "gcprogress.h"
#include "gcveil.h"
#include "../../common/salgitgraph.h"
#include "../../common/salgitpage.h"
#include "../../common/salgitsidebar.h"

#define GC_FRAME_CLASS L"TandemGitClientFrame"

// frees the WM_GC_ASYNC completions still queued for a window that is being destroyed
void GcDropQueuedAsync(HWND hwnd);
int GcFrameDestroyDrain(HWND hwnd);
// WM_GC_ASYNC: takes the completion of lParam (nullptr when it was already freed); the caller runs
// and deletes it. Every completion posted is registered, so the ones a closing window's queue
// threw away are freed at the plug-in's release (GcFreePendingAsync).
std::function<void()>* GcTakeAsync(LPARAM lParam);
// posts fn to hwnd as WM_GC_ASYNC (registered); false = not posted (fn dropped)
bool GcPostAsync(HWND hwnd, std::function<void()> fn);
void GcFreePendingAsync();
#define WM_GC_ASYNC (WM_APP + 4490)          // lParam = CGcAsyncDone*: runs on the window thread
#define WM_GC_THEMECHANGED (WM_APP + 4491)   // the theme changed: rebuild the look
#define WM_GC_OPENPATH (WM_APP + 4492)       // lParam = std::wstring* (a folder to open in a tab)
#define WM_GC_CLOSEALL (WM_APP + 4493)       // Release: close without questions (wParam = unattended)
#define WM_GC_FSCHANGE (WM_APP + 4494)       // the watcher saw a change (wParam = tab id)
#define WM_GC_HISTORYCLEARED (WM_APP + 4495) // ClearHistory: forget recent lists in memory
#define WM_GC_RELAYOUT (WM_APP + 4496)       // lay the window out again (a list sized by its rows changed)
#define GC_TIMER_PROGRESS 12                 // 451: the runs of operations, every 100 ms while one needs it

// --- workers ---

// runs 'work' on a worker thread of the plug-in (tracked: Release waits for them), then
// 'done' on the thread of 'target' (dropped when the window is gone). 458 review round 1 (V1-4): 0, or
// the error when the worker thread could not be made - then neither runs, and a caller that marked
// itself busy before (a clone's CloneCancel, BeginOp, Progress, a Loading flag) undoes that and says
// so (GcAsyncFailText)
DWORD GcAsync(HWND target, std::function<void()> work, std::function<void()> done);
// the text of a GcAsync failure (the system's words for its error)
std::wstring GcAsyncFailText(DWORD error);
// 458 review round 2: GcAsync for a caller with no busy state to undo (a question's data, a file to
// view or compare) - when no worker can be made, 'say' gets GcAsyncFailText (the request is said to
// have failed, never dropped in silence)
DWORD GcAsyncSay(HWND target, std::function<void()> work, std::function<void()> done, const std::function<void(const std::wstring&)>& say);
// 455 P7: runs 'run' on a worker while this (a window's) thread keeps answering its messages -
// sent messages, paint, timers and posted messages, never user input - inside a CGcModalScope
// (the window is not closed meanwhile, rule 143). For the short reads a question or a command
// needs before it opens: a slow Git (a network drive, an antivirus) never stops the window.
// The caller holds no pointer into a tab's lists across the call (a refresh may end meanwhile).
CGcResult GcRunPumped(const CGcRun& run);
void GcPumped(std::function<void()> work); // the same for any work (several Git runs)
// 458 (R7-1): GcRunPumped for a dialog's Git call that may wait for a helper: when it takes longer than
// a moment a box above 'owner' says so with Cancel, which ends the run's job (a write too); the run's
// own Cancel (the tab's: the window closing) ends it as well. Review round 1 (V1-1): 'run' is copied
// once and that copy's Stdin wiped (and a Secret run's output not handed over); the result is moved out
CGcResult GcRunWaitBox(HWND owner, const CGcRun& run, const std::wstring& title);
// 458 (R3-4): a password of a server changed (Sign In Enter / Replace, the Passwords page); a background
// fetch paused for that server since 'seq' may try again. Any thread
void GcBgLiftNote(const std::string& protocol, const std::string& host);
unsigned GcBgLiftSeq();
bool GcBgLiftedSince(unsigned seq, const std::string& url);
// cancels and waits for all workers (Release)
BOOL GcWorkersStop(int waitMs, BOOL force = FALSE); // 455 P3: force = kill what did not end in time
int GcWorkersRunning();
extern std::atomic<int> GcFrameOpsRunning; // FR-016: operations of the Git window (any thread may read)
void GcUnregisterClasses();                // plug-in unload, after every window is gone

// --- the repository of one tab ---

struct CGcFileItem // a row of a file list
{
    std::string Path, OrigPath; // UTF-8, '/' separators
    char Status = 'M';          // tile letter
    char Index = '.', Work = '.';
    bool Staged = false; // File Status: in the staged list
    bool Conflict = false;
    bool Submodule = false;
    bool Lfs = false;
    std::string ConflictKind;
};

struct CGcTabRepo
{
    int Id = 0;
    int Rank = -1; // 462: its index in the saved tabs of the last session (set while they are restored), -1 none
    CGcRepoPaths Paths;
    CGcRepoSettings Settings;
    std::shared_ptr<CGcCommandLog> Log = std::make_shared<CGcCommandLog>(); // shared with running jobs
    std::shared_ptr<CGcCancel> Cancel = std::make_shared<CGcCancel>();
    bool Untrusted = false;
    std::vector<std::wstring> Neutralize;      // Untrusted: "-c" values that switch the repository's programs off
    std::vector<CSalGitTrustFinding> Findings; // Untrusted: what the trust scan found (the band's Trust)
    std::shared_ptr<CGcTrustLive> Live;        // Untrusted with includes: scanned again (review round 4, D-F1)
    std::wstring SafeDir;
    HWND OwnerWnd = NULL; // 457: the Git window (a sign-in question of the tab's runs goes there)
    CGcRepoState State;
    bool Refreshing = false, RefreshAgain = false, RefreshAgainHistory = false; // one refresh at a time
    std::vector<CSalGitRef> Refs;
    std::vector<std::string> Remotes; // "origin", ...
    bool BgFetching = false;          // a background fetch runs (Q045): operations wait for it
    // 455 P6: the background fetch's own cancel - closing the window lets it finish (the plug-in's
    // Release waits for it, then ends it); closing the tab ends it
    std::shared_ptr<CGcCancel> BgCancel = std::make_shared<CGcCancel>();
    DWORD BgFetchTick = 0; // when the last background fetch started (0 = never)
    // 457: why the last background fetch could not sign in, in words ("" = it could, or none ran);
    // the Git window shows it in its band (review 457 #10: the result was thrown away)
    std::wstring BgSignIn;
    bool BgSignInButton = false; // the band offers Sign In... (a password; never for SSH)
    // 458 (R3-4, decisions Q4): the background fetch pauses after a background run the server refused
    // (a stored password sent again every interval could lock the account) - in memory only, ended with
    // the tab or the program; lifted by a successful network run of the tab in the foreground, a
    // successful Sign In Enter / Replace or a Passwords page change for the server (GcBgLiftedSince).
    // Foreground runs are never held back; the band keeps the failure's text
    bool BgPaused = false;
    std::string BgPausedUrl;  // the server the refusal named ("" = any change of a password lifts it)
    unsigned BgPausedSeq = 0; // GcBgLiftSeq() when it paused
    std::vector<CSalGitStash> Stashes;
    CSalGitStatus Status;
    bool StatusValid = false;
    std::string HeadOid;    // "" = unborn
    std::string HeadBranch; // short name, "" = detached
    std::string Upstream;   // refs/remotes/...
    std::string Push;       // refs/remotes/...: where a push that names nothing goes (%(push), 451)
    std::string PushRemote; // its remote (%(push:remotename)); SalGitPushDest gives the destination
    int Ahead = 0, Behind = 0;
    bool UsesLfs = false;
    bool Stale = false; // changed while inactive
    bool StaleAsk = false; // 503: the reads were stopped - the banner asks for F5 also with AutoRefresh on
    bool RefreshPending = false;
    bool Loaded = false;                    // the first refresh arrived
    bool RefsOk = false;                    // 460: the last refresh read the refs (Refs is the whole list)
    unsigned Generation = 0;                // of the last refresh started
    std::string UserName, UserEmail;        // the commit identity
    CSalGitPullMode PullConfig = sgpmUnset; // pull.rebase / pull.ff of the effective configuration
    // history
    std::vector<CSalGitLogRecord> Commits;
    std::unique_ptr<CSalGitGraph> Graph = std::make_unique<CSalGitGraph>(10);
    bool HistoryLoading = false, HistoryComplete = false, HistoryCapped = false;
    // 508: a read asked for the history while the tab was not shown - its activation loads it
    // (SalGitHistoryOnRead / SalGitActivateHistory); LoadHistory clears it
    bool HistoryWanted = false;
    unsigned HistoryGen = 0;
    // 455 O2: how the loaded history's parents are drawn (first parent only, or none when a
    // filter leaves out the commits between); 455 P9: the history load's own cancel - a new load
    // ends the one it replaces
    CSalGitGraphMode GraphMode = sggmFull;
    std::shared_ptr<CGcCancel> HistoryCancel;
    std::string HistoryError;
    // operation
    int BusyOp = 0; // IDS_OP_* of the running write / network operation, 0 = none
    std::shared_ptr<CGcCancel> OpCancel;
    std::shared_ptr<CGcOpRun> Run;       // 451: the last operation's run (its progress window, its result)
    std::function<bool()> DeferredStart; // 461 FR-024: the operation's start, after the background fetch
    // view state
    int View = 1;                     // 0 File Status, 1 History
    std::vector<std::string> SelOids; // History selection
    std::string FocusOid;
    std::vector<std::string> NavBack, NavForward;
    // "S:<section>", "F:<folder>", "R:<remote>"; 460: restored from Settings.Sidebar when the tab opens
    std::set<std::string> SidebarCollapsed = SalGitSidebarDefaultCollapsed();
    std::vector<std::pair<std::string, std::string>> Upstreams; // local branch -> its upstream (badges)
    std::wstring DraftMessage;
    bool Amend = false;
    std::vector<std::wstring> Banners; // dismissed banner keys
    CSalGitJournalEntry LastOp;        // the last operation (Edit > Undo)
    bool LastOpValid = false;
    std::wstring Title() const;
    CGcRepoCtx Ctx() const
    {
        CGcRepoCtx c;
        c.Top = Paths.TopLevel;
        c.Ceiling = SalGitCeilingOf(Paths.TopLevel); // review round 4 (F-F1)
        c.Untrusted = Untrusted;
        if (Untrusted)
        {
            c.Neutralize = Neutralize;
            c.Live = Live;
        }
        c.SafeDir = SafeDir;
        c.Log = Log.get();
        c.Cancel = Cancel.get();
        c.KeepLog = Log;
        c.KeepCancel = Cancel;
        c.SignInOwner = OwnerWnd;
        c.TabId = Id;
        c.TabTitle = Title();
        return c;
    }
    bool IsBare() const { return Paths.Bare; }
    const CSalGitRef* FindRef(const std::string& full) const
    {
        for (const CSalGitRef& r : Refs)
            if (r.FullName == full)
                return &r;
        return nullptr;
    }
};

// --- the window ---

class CGcFrame;

class CGcSidebar : public CGcListOwner
{
public:
    enum RowKind
    {
        srSection,
        srFileStatus,
        srHistory,
        srBranchFolder,
        srBranch,
        srTag,
        srRemote,
        srRemoteBranch,
        srStash,
        srFilter, // the branch filter field (the edit Filter lies over it)
    };
    struct Row
    {
        RowKind Kind;
        int Section = 0; // IDS_SB_* of the section
        int Indent = 0;
        std::wstring Text;
        std::string Ref; // full ref name / stash ref / folder path
        std::string Oid; // a stash's commit: its identity (its ref moves when a stash is added)
        int Ahead = 0, Behind = 0;
        bool Current = false;
        bool Collapsed = false;
        int Count = 0;
    };
    CGcFrame* Frame = nullptr;
    CGcList List;
    HWND Filter = NULL;
    COLORREF Bg = 0; // the list's background (BgSidebar)
    std::vector<Row> Rows;
    void Rebuild();
    virtual int ListCount(CGcList* l) override { return (int)Rows.size(); }
    virtual void ListPaintRow(CGcList* l, HDC dc, int row, const RECT& r, const CGcRowState& st) override;
    virtual void ListSelChanged(CGcList* l) override;
    virtual void ListActivate(CGcList* l, int row) override;
    virtual void ListContext(CGcList* l, int row, POINT screen) override;
    virtual bool ListClick(CGcList* l, int row, POINT client, bool dbl) override;
    virtual bool ListSelectable(CGcList* l, int row) override;
    virtual bool ListKey(CGcList* l, UINT vk) override;
    virtual void ListScrolled(CGcList* l) override;
    int FilterRow() const;
    bool Filtering() const; // 460: the branch filter holds text (every group shows expanded)
    void PlaceFilter();     // the edit over its row (hidden while the row is scrolled away)
};

class CGcHistoryView : public CGcListOwner
{
public:
    CGcFrame* Frame = nullptr;
    CGcBand FilterBar;
    HWND JumpEdit = NULL, AuthorEdit = NULL, MessageEdit = NULL;
    CGcList List;
    bool ShowWorktreeRow = false; // the "Uncommitted changes" pseudo row
    std::string AuthorFilter, MessageFilter;
    int CommitRow(int listRow) const { return listRow - (ShowWorktreeRow ? 1 : 0); }
    int ListRowOf(int commitRow) const { return commitRow + (ShowWorktreeRow ? 1 : 0); }
    void UpdateFilterBar();
    virtual int ListCount(CGcList* l) override;
    virtual void ListPaintRow(CGcList* l, HDC dc, int row, const RECT& r, const CGcRowState& st) override;
    virtual void ListSelChanged(CGcList* l) override;
    virtual void ListActivate(CGcList* l, int row) override;
    virtual void ListContext(CGcList* l, int row, POINT screen) override;
    virtual bool ListKey(CGcList* l, UINT vk) override;
    virtual std::wstring ListTooltip(CGcList* l, int row, POINT client) override;
    virtual std::wstring ListEmptyText(CGcList* l) override;
    virtual void ListColumnsChanged(CGcList* l) override;
    void PaintGraph(HDC dc, int commitRow, const RECT& cell, bool selected);
    bool HiddenColumn(int id) const { return (HiddenColumns & (1u << id)) != 0; }
    unsigned HiddenColumns = 0;
    std::string SaveColumns() const;
    void LoadColumns(const std::string& s);
    void InitColumns();
};

class CGcFilesView : public CGcListOwner // the changed files of the selected commit(s) / File Status lists
{
public:
    CGcFrame* Frame = nullptr;
    CGcList List;
    CGcBand Header;
    std::vector<CGcFileItem> Files;
    int Kind = 0;                   // 0 History changed files, 1 staged, 2 unstaged
    std::string ContextA, ContextB; // History: compare a..b ("" b = working tree)
    bool Loading = false;
    virtual int ListCount(CGcList* l) override { return (int)Files.size(); }
    virtual void ListPaintRow(CGcList* l, HDC dc, int row, const RECT& r, const CGcRowState& st) override;
    virtual void ListActivate(CGcList* l, int row) override;
    virtual void ListContext(CGcList* l, int row, POINT screen) override;
    virtual bool ListClick(CGcList* l, int row, POINT client, bool dbl) override;
    virtual bool ListKey(CGcList* l, UINT vk) override;
    virtual void ListSelChanged(CGcList* l) override;
    virtual std::wstring ListEmptyText(CGcList* l) override;
    virtual std::wstring ListTooltip(CGcList* l, int row, POINT client) override;
    virtual void ListFocusChanged(CGcList* l, bool focus) override;
    virtual void ListScrolled(CGcList* l) override;
    std::vector<CGcFileItem> Selected() const;
    void UpdateHeader();
    int LaidOutCount = -1; // the row count the stacked layout sized the list for
};

class CGcDetailsView : public CGcWnd
{
public:
    CGcFrame* Frame = nullptr;
    HWND Message = NULL; // read-only multi-line edit with the full message
    bool HasCommit = false;
    CSalGitShowRecord Rec;
    std::wstring Placeholder;
    std::vector<std::pair<RECT, std::string>> Links; // parent links -> oid
    RECT CopyRect = {0, 0, 0, 0};
    int HeaderHeight = 0;
    int HotLink = -1;
    bool Tracking = false;
    HWND Create(HWND parent, int id);
    void SetCommit(const CSalGitShowRecord* rec, const std::wstring& placeholder);
    void Layout();
    virtual LRESULT WndProc(UINT msg, WPARAM wParam, LPARAM lParam) override;

private:
    void Paint(HDC dc);
};

// the start panel: the empty state of the window (no tab) and the content of the "New Tab" page
// (452): what to do next, and the recent repositories
class CGcWelcome : public CGcWnd
{
public:
    CGcFrame* Frame = nullptr;
    struct Item
    {
        int Cmd;
        int IconId;
        std::wstring Text, Sub;
        RECT Rect;
        std::wstring Path;    // 452: a recent item - the entry's top level (the commands act on it)
        std::string Identity; // 452: a recent item - the entry's identity
        bool Open = false;    // 452: a recent item - open in a tab of the window (not removable)
        bool Cut = false;     // 452: the second line was shortened (the tooltip shows it whole)
    };
    std::vector<Item> Items;
    int Hot = -1, Focus = 0;
    int Pressed = -1; // 452: the row the left button went down on (a click needs both on one row)
    bool Tracking = false;
    RECT FolderRect = {0, 0, 0, 0}; // 452: the folder line (empty when none)
    bool FolderCut = false;         // 452: the folder line was shortened
    HWND Create(HWND parent, int id);
    void Rebuild();
    // 452: the index of item 'cmd', -1 none
    int ItemOf(int cmd) const;
    int RecentCount() const;
    // 452: Remove from List on the focused recent item (refused with a beep for an open one)
    void RemoveFocused();
    // 452: the focused item is a recent entry that may be removed (not open in a tab)
    bool CanRemoveFocused() const;
    virtual LRESULT WndProc(UINT msg, WPARAM wParam, LPARAM lParam) override;

private:
    HWND Tip = NULL;
    std::wstring TipKey;      // the tooltips set (rectangles + texts)
    UINT_PTR TipCount = 0;    // tools 1..TipCount
    std::wstring ShownFolder; // 452: the folder of the page the items were built for
    int KeepTop = -1;         // 452: after a removal the rows stay where they were (until a resize)
    int LastTop = 0;          // the top of the content in the last paint
    void Paint(HDC dc);
    // 452: the window text (screen readers; the GUI probes): the focused item, the heading, the
    // folder line - set again (and announced) when it changes
    void UpdateText();
    void MoveFocus(int item);
    void ContextMenu(int item, POINT screen);
    void RemoveItem(int item);
    void UpdateTips();
};

// 452: the "New Tab" page - a tab of its own that shows the start panel. It is not a repository:
// while it is the active tab Active == -1 and Repo() == nullptr, so every repository command and
// view behaves as without a repository. Never saved with the open tabs. 459: the window never
// shows a state without a tab - with no repository tab the page is its only tab (its empty state).
struct CGcNewTabPage
{
    bool Exists = false;
    // (462: the page has no stored position - it is always the strip's last item, PagePos())
    unsigned Serial = 0; // this page instance: a request made on it carries it (0 = another route)
    std::wstring Folder; // the folder it was shown for (not inside a repository), else empty
    int PrevTabId = 0;   // the repository tab active before it (where closing it returns), 0 none
};

struct CGcSplit // a splitter between two panes
{
    int Id = 0;
    bool Vertical = true; // true: a vertical bar between left and right
    RECT Bar = {0, 0, 0, 0};
};

// what OpenPath's discovery found (read on a worker, acted on in OpenPathDone)
struct CGcOpenPathResult
{
    CGcGitInfo Git;
    CGcDiscoverResult Res = gdrError;
    CGcRepoPaths Paths;
    std::wstring Message;
    std::vector<CSalGitTrustFinding> Findings;
    std::wstring Folder;
};

class CGcFrame : public CGcWnd
{
public:
    CGcFrame();
    ~CGcFrame();

    // creates the window on the current thread
    bool CreateFrame(const std::vector<std::wstring>& openPaths);
    // opens (or activates) the repository of 'folder' in a tab; the window thread; 'pageSerial'
    // (452): the serial of the "New Tab" page the request was made on, 0 = another route
    void OpenPath(const std::wstring& folder, bool interactive, unsigned pageSerial = 0);
    void CloseTab(int index);
    bool CanClose(bool ask);

    std::vector<std::unique_ptr<CGcTabRepo>> Tabs;
    int Active = -1;
    CGcTabRepo* Repo() { return Active >= 0 && Active < (int)Tabs.size() ? Tabs[Active].get() : nullptr; }

    // --- 452: the "New Tab" page ---
    CGcNewTabPage Page;
    unsigned NextPageSerial = 1;
    bool PageActive() const { return Page.Exists && Active < 0; }
    // 462: the page is always the last item of the strip (after every repository tab, before "+")
    int PagePos() const { return (int)Tabs.size(); }
    // 462: moves repository tab 'from' to index 'to' (drag and drop, Ctrl+Shift+PgUp / PgDn);
    // 'activate': the moved tab becomes the active one; saves the order
    void MoveTab(int from, int to, bool activate);
    // 462: the saved active tab of the last session ended its restore without a tab: the leftmost
    // restored tab takes the start page's place (only while that page is still active)
    void RestoreWantedEnded(const std::wstring& folder);
    // the serial a request made now on the start panel carries (0: not on the page)
    unsigned ActiveSerial() const { return PageActive() ? Page.Serial : 0; }
    // the repository the dialogs start from: the active one, else the one active before the page
    CGcTabRepo* ContextRepo();
    // shows the page (creates it at the end, or activates the one that exists); 'folder' != NULL:
    // the page is shown for that folder (not inside a repository), NULL keeps its folder
    void ShowPage(const std::wstring* folder);
    // closes the page; when it was active, the tab active before it follows - none left (459): the
    // window closes (WM_CLOSE: a refused close leaves the page)
    void ClosePage();
    // removes the page from the strip without showing anything (a repository takes its place)
    void DropPage();
    // the tab holding the repository (identity, else the top level), -1 none
    int TabOfRepo(const std::string& identity, const std::wstring& topLevel);
    int TabIndexById(int id);
    // activates strip item 'strip' (a repository tab or the page)
    void ActivateStrip(int strip);
    // removes a recent entry (the start panel's Remove from List); refused for an open repository
    bool ForgetRecent(const std::wstring& path, const std::string& identity);

    // children
    CGcTabs TabStrip;
    CGcToolbar Toolbar;
    CGcSidebar Sidebar;
    CGcHistoryView History;
    CGcFilesView Changed; // History: changed files
    CGcDetailsView Details;
    CGcFilesView StagedList; // File Status
    CGcFilesView UnstagedList;
    CGcBand StatusFilterBar; // File Status: show / sort
    CGcBand CommitBar;       // the commit box's band (identity, options, commit button)
    HWND CommitEdit = NULL;
    CGcBand Banner;
    CGcBand ProgressBar; // progress / error panel
    CGcBand StatusBar;
    CGcWelcome Welcome;           // no tab
    CGcBand RulerBand;            // the 50 / 72 ruler + counter above the commit message
    CGcVeil Veil;                 // 461: over the views of a locked repository (FR-019)
    RECT VeilRect = {0, 0, 0, 0}; // where it goes (Layout): below the toolbar, above the strip
    std::wstring ErrorText;       // the error panel's details
    bool ErrorShown = false;
    int StatusShow = 0; // File Status filter: 0 pending, 1 conflicts, 2 untracked, 3 ignored, 4 all, 5 modified
    bool CommitAmend = false, CommitSignOff = false, CommitNoVerify = false, CommitPush = false;

    // layout
    int SidebarW = 240, LowerRatio = 400, FilesRatio = 400, StatusSplit = 500, CommitH = 150;
    bool SidebarVisible = true;
    std::vector<CGcSplit> Splits;
    int DragSplit = -1;
    POINT DragStart = {0, 0};
    int DragStartValue = 0;
    RECT MainRect = {0, 0, 0, 0};
    void Layout();
    void ApplyView();
    HMENU MenuBar = NULL;
    bool SidebarShownNow = true; // the last layout showed the sidebar (else the views' switch buttons show)
    void UpdateViewSwitch();
    HBRUSH MenuBarBrush = NULL; // the Light menu bar's background (bg.chrome); Dark uses the engine's brush
    void PaintMenuBarLine();
    void BuildMenu();
    void UpdateMenu(HMENU popup);
    void UpdateToolbar();
    void UpdateStatusBar();
    void NoteOps();             // GcFrameOpsRunning = the operations running now (FR-016)
    bool ReadsStalled = false;  // a read printed nothing for 30 s (the band "Git does not answer")
    void BackgroundFetchTick(); // Q045: the opt-in background fetch of the open repositories
    void UpdateBanner();
    void UpdateTitle();
    void UpdateTabs();
    void UpdateCommitBar();

    // data
    void Refresh(CGcTabRepo* repo, bool history);
    void LoadHistory(CGcTabRepo* repo);
    void SelectCommits();
    void ShowWorktreeChanges();
    void RebuildStatusLists();
    void RefreshLater(CGcTabRepo* repo, int ms);
    void OnFsChange(int tabId);

    // commands
    void OnCommand(int id, HWND from, int code);
    // the strip's progress of something that is not an operation's run (opening, refreshing)
    void Progress(int opId, const std::wstring& text, int percent);
    void EndProgress();
    // --- 451: the runs of operations (gcprogress.cpp) ---
    std::shared_ptr<CGcOpRun> NewRun(CGcTabRepo* repo, int opId, const std::vector<CGcRunStep>& steps, const std::wstring& name);
    void CancelRun(const std::shared_ptr<CGcOpRun>& run);
    void AckRun(const std::shared_ptr<CGcOpRun>& run);
    void HoldRun(const std::shared_ptr<CGcOpRun>& run); // hidden while the operation asks its follow-up questions
    void FinishRun(const std::shared_ptr<CGcOpRun>& run, const CGcResult& r, bool handled, const std::wstring& message);
    std::shared_ptr<CGcOpRun> ShownRun(); // the active tab's run not closed yet, else the clone's
    void TickRuns();
    void UpdateProgressStrip();
    void UpdateTaskbar();
    void ReleaseRuns();
    bool ProgressDialogMessage(MSG* msg);
    // --- 461: the repository locked while its operation runs or its result is shown (gcveil.cpp) ---
    bool RepoLocked(const CGcTabRepo* repo) const;                      // SalGitRunLocks
    bool UpdateLock(unsigned long long now);                            // the veil, the commands, the note; TRUE: the timer is needed
    bool LockFilter(MSG* msg);                                          // input to a locked view: TRUE = consumed
    bool StartOp(CGcTabRepo* repo, const std::function<bool()>& start); // FR-024: now or after the background fetch
    bool LockShown = false;                                             // the commands look locked (503: while the veil is shown)
    bool DoneNoteShown = false;                                         // the status bar shows "<op> finished." (FR-025)
    std::vector<HWND> PwDestroyLater;                                   // progress windows closed inside a menu, box or loop (rule 143)
    // --- 503: nothing on screen for less than a second (specs/503-git-ui-smooth) ---
    CSalGitShowHold VeilHold;  // the active tab's veil
    int VeilTab = 0;           // ... of this tab (another tab: the hold starts again)
    CSalGitShowHold StripHold;                // the progress strip
    int StripTab = 0;                         // ... of this tab (another tab: the hold starts again)
    std::shared_ptr<CGcOpRun> StripLastRun;   // the run the strip showed last (held: what it came to)
    bool StripHolding = false;                // the strip is held (the run timer is needed)
    bool StripOverlay = false;                // the strip lies over the views (the active tab locked when it came): they do not move
    struct CGcPwLinger
    {
        HWND Hwnd = NULL;
        unsigned long long Until = 0;
        int TabId = 0;
    };
    std::vector<CGcPwLinger> PwLinger; // ended windows of a quick success staying their minimum time
    void EndLingers(bool all);         // destroys those whose time passed (all: every one)
    void RefreshStaleOnActivate();     // the active tab refreshed when its window or progress window is activated
    std::shared_ptr<CGcOpRun> CloneRun;
    std::shared_ptr<CGcOpRun> StripRun; // the run the strip shows now (its buttons act on it)
    std::wstring StripSig;              // what the strip shows (no relayout for the same)
    bool RunTimer = false;
    UINT RunTimerMs = 0; // 100 while a run moves, 1000 while only an ended result waits (review 451)
    ITaskbarList3* Taskbar = nullptr;
    int TaskbarState = -1, TaskbarValue = -1;
    bool FreeProgress = false;
    int FreeProgressOp = 0, FreeProgressPercent = -1;
    std::wstring FreeProgressText;
    std::wstring ErrorLine; // the free error panel's line
    void UpdateCommitHint();
    // the commit box gets a text from the program: a multi-line edit sends no EN_CHANGE for it, the
    // counter, the ruler and the Commit button are updated here
    void SetCommitText(const WCHAR* text);
    void ShowError(int opId, const std::wstring& message);
    void ShowInfo(const std::wstring& message);
    // starts an operation of 'repo': its run (the steps shown; empty = one step), FALSE when the tab
    // is busy (its running window is shown, S13)
    bool BeginOp(CGcTabRepo* repo, int opId, const std::vector<CGcRunStep>& steps = std::vector<CGcRunStep>(),
                 const std::wstring& name = std::wstring());
    void EndOp(CGcTabRepo* repo);
    CGcTabRepo* TabById(int id);
    // 455 T1: activates the tab with this id (the tab of a follow-up question): the tab or nullptr;
    // never switched under an open question or box of this thread (review of 455, M1: a command
    // waiting in its question would then run in the other tab) - the tab is returned without the
    // switch, or nullptr with mustBeActive
    CGcTabRepo* ActivateTabById(int id, bool mustBeActive = false);
    // 455 (review M1): runs 'fn' now, or once no question or box of this thread is open (work that
    // makes another tab the active one, like WM_GC_OPENPATH)
    void WhenNoModal(std::function<void()> fn);
    // the end of OpenPath's discovery (455, review round 2: held under an open question)
    void OpenPathDone(std::shared_ptr<CGcOpenPathResult> res, bool interactive, bool restore, unsigned pageSerial);
    int Box(const std::wstring& text, UINT type);
    void ShowDiff(const CGcFileItem& file, int kind, const std::string& a, const std::string& b);
    std::wstring AbsPath(const std::string& relU8) const;
    std::wstring AbsPathIn(const CGcTabRepo* repo, const std::string& relU8) const;
    void NavigateTo(const std::string& oid, bool record = true);
    void SetView(int view);
    void FocusNextPane(bool back);
    void ContextMenuToolbar(POINT screen);
    void CommitNow(bool stageAll);
    void RunJournalUndo();

    virtual LRESULT WndProc(UINT msg, WPARAM wParam, LPARAM lParam) override;

    void ActivateTab(int index);
    // 452: keeps the active repository tab's draft before the page (or another tab) takes over
    void LeaveActiveRepo();
    // 452: the view without a repository (the page): panel, toolbar, title
    void ShowNoRepoView();
    void SaveOpenTabs();
    // 459: a restore of the last session ended (whatever its outcome)
    void ForgetPendingRestore(const std::wstring& folder);
    void LoadHistoryMore(CGcTabRepo* repo, CGcLogQuery q, unsigned gen);
    void AppendHistory(int id, unsigned gen, std::vector<CSalGitLogRecord>& batch);
    void LoadMoreHistory();
    void CreateChildren();
    void OnEditNotify(int id, int code, HWND h);
    void OnThemeChanged();
    void OnDpiChanged();
    void SaveWindowState();
    bool AnyBusy() const;
    int ActiveId();
    std::vector<CGcFileItem> CurrentFiles(int* kind); // the files the Actions commands work on
    // 503: 'look' = for the toolbar's and the commit bar's look - a locked repository looks locked only
    // while the veil shows it (no grey flash for a quick operation; the command is refused anyway)
    bool CmdEnabled(int id, bool look = false);
    int CmdChecked(int id); // -1 = not a check item, 0 / 1
    void ApplyHistoryFilters();
    void JumpTo(const std::wstring& what);
    void OpenTerminal();
    void UpdateRuler();
    bool CommitHasSummary() const;   // the message's first line has text
    bool CommitSummaryShown = false; // what the Commit button's state was built for
    HMENU RecentMenu = NULL;
    void UpdateStatusFilterBar();
    void FillRecentMenu();
    unsigned SelectionGen = 0;
    CGcFilesView* FilesFocus = nullptr; // the file list the Actions commands work on
    std::string CtxRef, CtxOid;         // the reference / commit of a context menu command
    HWND LastFocus = NULL;
    RECT CommitAvatarRect = {0, 0, 0, 0}, CommitBoxRect = {0, 0, 0, 0};
    std::wstring BannerKey;
    int ProgressPercent = -1;

    HACCEL Accel = NULL;
    bool ClosePending = false;
    std::vector<std::pair<bool, std::wstring>> HeldPaths;       // WM_GC_OPENPATH while a box was open (interactive, path)
    std::vector<std::pair<unsigned, std::wstring>> HeldNotRepo; // 452: "not a repository" results while a box was open (serial, folder)
    std::vector<std::wstring> PendingRestores;                  // 459: tabs of the last session still being restored (saved as open)
    std::vector<std::wstring> SessionOrder;                     // 462: the saved tabs at the start, in their order (the ranks)
    std::wstring WantActive;                                    // 462: the saved active tab still awaited (empty = none)
    std::wstring SessionActive;                                 // 462: the tab active when the tabs were saved (empty = none)
    std::vector<std::wstring> MentionedRestores;                // 462: saved tabs the start opens itself (its own folders) - ranked once
    bool TakeMentioned(const std::wstring& topLevel);           // 462: one of them arrives (removed; TRUE = it keeps its rank)
    unsigned WantActivePage = 0;                                // 462: the serial of the start page it is to replace
    int SessionRankOf(const std::wstring& topLevel) const;      // 462: its index in SessionOrder, -1 none
    bool WaitingForActive() const;                              // 462: WantActive set and its start page still the active one
    std::vector<std::function<void()>> HeldCalls;               // 455 (review M1): work that switches the tab, while a box was open
    bool Unattended = false;
    bool ClosingAll = false; // WM_GC_CLOSEALL came: no held call runs any more (review round 4)
    int NextTabId = 1;
    std::shared_ptr<CGcCancel> CloneCancel; // a clone running (it has no tab yet; CloneRun->Cancel)
    int DeclaredUnattended = -1;            // 455 P4: the last SetWindowClosesUnattended (-1 none yet)
    UINT_PTR RefreshTimer = 0;

private:
    void PaintSplitters(HDC dc);
    int SplitAt(POINT p) const;
    void OnTabsCommand(int code, int strip); // 452: 'strip' = the strip's item index (the page included)
};

// the thread of one Git window
class CGcFrameThread : public CThread
{
public:
    CGcFrameThread(const std::vector<std::wstring>& paths) : CThread("Git Client Window"), Paths(paths) {}
    virtual unsigned Body() override;

private:
    std::vector<std::wstring> Paths;
};

// opens a Git window for 'paths' (main thread; a new thread), or hands the paths to the open
// window when one exists (one window: tabs)
void GcOpenWindow(const std::vector<std::wstring>& paths);
// broadcasts to all Git windows
void GcBroadcast(UINT msg, WPARAM wParam, LPARAM lParam);
// the open window (any thread), NULL if none
HWND GcMainFrameWindow();
