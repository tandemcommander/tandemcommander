// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcprogress.h - feature 451: the progress of a Git window's operation (contracts/progress-window.md,
// contracts/git-steps.md). CGcOpRun is one run of an operation's steps: the worker reports into it
// (under its lock), the window's 100 ms timer reads it and shows it in three places - the progress
// window (CGcProgressWnd, modeless, owned by the Git window, one per run, visible only while its
// tab is active), the strip at the bottom of the Git window and the taskbar button.

#pragma once

#include "../../common/salgitprogress.h"
#include "gcprocess.h"

class CGcFrame;
class CGcProgressWnd;
struct CGcTabRepo;

enum CGcStepState
{
    gssPending,
    gssRunning,
    gssDone,
    gssFailed,
    gssSkipped,
    gssStopped, // it ran and Cancel stopped it
};

struct CGcRunStep
{
    std::wstring Title;
    CSalGitStepKind Kind = sgstOther;
    CGcClass Class = gccWrite; // gccWrite: never cancelled
    bool Restores = false;     // brings back what the run put aside: runs after a cancel too (D4)
    int NoCancelId = 0;        // the note while it runs (0 = IDS_PW_NOCANCEL / IDS_PW_NOCANCEL1)
    std::wstring NoCancelArg;  // %s of the note (the setting that made a pull one step)
    std::wstring Target;       // %s of a silent phase ("Checking out %s...")
    std::wstring Remote;       // a fetch: the remote it contacts (or "all remotes")
    bool ErrIsMessage = false; // every stderr line is worth reading (a commit: hooks print there)
    bool ReportsTags = false;  // 507: a push with the branch's tags - the tags it created are named at the end
    CGcStepState State = gssPending;
};

// what the worker reported; a copy for the UI thread
struct CGcRunSnap
{
    std::vector<CGcRunStep> Steps;
    int Current = -1;
    int Next = 0; // the step the worker starts next (one after the last ended step)
    CSalGitProgressLine Line; // the last progress line of the current step (IsProgress = false: none yet)
    unsigned long long LastOutput = 0; // GetTickCount64 of the last piece of output (0 = none in this step)
    unsigned long long StepStart = 0;
    unsigned long long WriteSince = 0; // the start of the current series of write steps (0 = none)
    bool HooksExist = false; // the current step has a hook to run (S17)
    unsigned OutGen = 0;     // changes with the output
    unsigned Gen = 0;        // changes with anything
};

class CGcOpRun
{
public:
    // set on the UI thread before the worker starts; read only afterwards
    int TabId = 0; // 0 = the clone (no tab)
    int OpId = 0;
    std::wstring Name;    // the operation for headings ("Pull", "Fetch LFS Content")
    std::wstring Repo;    // the repository's name
    std::wstring Subject; // "main -> origin/main" (may be empty)
    std::wstring Contact; // the remote or host for "Contacting %s..."
    std::wstring Target;  // a clone: the folder it creates (the sub-line, UX review 451)
    bool Refocus = false; // the window had the focus when HoldRun hid it (UI thread)
    int IconId = 0;
    std::shared_ptr<CGcCancel> Cancel = std::make_shared<CGcCancel>();
    std::shared_ptr<CGcRunWatch> Watch = std::make_shared<CGcRunWatch>();

    CGcOpRun() = default;
    CGcOpRun(const CGcOpRun&) = delete;
    CGcOpRun& operator=(const CGcOpRun&) = delete;

    // --- worker side (any thread) ---
    void SetSteps(const std::vector<CGcRunStep>& steps); // also on the UI thread before the start
    void BeginStep(int step, const std::string& command);  // command = the redacted "git ..." line
    void EndStep(int step, CGcStepState state);
    void SetHooksExist(bool e);
    void Output(const std::string& piece, bool cr, bool err);
    // the CGcRun parts of a step: cancel (never for a write step), progress, output, the job
    void Attach(CGcRun& run, int step);
    bool CancelRequested() const { return Cancel->IsCancelled(); }

    // --- UI thread ---
    CGcRunSnap Read() const;
    std::vector<std::string> OutputLines(long long* firstMessage, bool* hasMessage) const;
    std::string OutputText() const;
    unsigned OutputGen() const;
    // the current step may be cancelled now
    bool CanCancel() const;

    // UI-thread-only state (the timer's decisions, contracts/progress-window.md)
    CSalGitRunState State = sgrsRunning;
    unsigned long long StartTick = 0, EndTick = 0, StopTick = 0;
    // 461: the end is decided by the outcome, a question, a message and the option only (FR-005)
    bool Asked = false;           // a question for the person during the run (sign-in, a follow-up, Git's own window)
    bool Kept = false;            // a success that stays until closed (SalGitSuccessKept, set at the end)
    bool AutoClosed = false;      // a clean success closed at its end: the status bar's note (FR-025)
    bool WaitingBg = false;       // the start waits for the tab's background fetch to end (FR-024)
    bool Acknowledged = false;    // the end state was closed
    bool StripShown = false;      // the strip showed it while it ran
    bool Sounded = false;         // the failure's sound and announcement were given (once, M5)
    bool Held = false;            // the operation asks its follow-up questions: the window stays hidden (S20)
    bool Flashed = false;         // the taskbar flash of the end was given
    bool HasMessage = false;      // at the end: a message worth reading was seen
    std::vector<std::wstring> TagsPushed; // 507: a success of a push with tags - the tags it created (the note names them)
    std::wstring Headline;        // failure: why, in words (the strip, the sub-line)
    std::wstring Message;         // failure: the whole message (Details, Copy)
    bool SignInButton = false;    // 457: a sign-in failure of http(s): the window offers Sign In...
    std::string SignInUrl;        // ... for this server
    std::wstring SignInText;      // 457: a sign-in failure's sentences - the headline (before Git's "fatal:" line)
    int OutcomeId = 0;            // after a cancel: IDS_PW_OUT_* (0 = none)
    bool OutcomeRestored = false; // ... and IDS_PW_OUT_RESTORED on a second line
    std::wstring OutcomeArg;
    std::wstring StashKept;      // the message of a stash the run left in the list
    std::wstring NotRemembered;  // 458 (R2-5): "Not remembered: <reason>" - the store did not take a password / mark
    CGcProgressWnd* Wnd = nullptr; // the window (owned by the Git window; it deletes itself)
    unsigned long long LastAnnounce = 0, PhaseSince = 0;
    std::wstring PhaseKey, AnnouncedKey; // the phase shown / announced last (M1)
    // 503 (FR-004 - FR-006): what the window, the strip and the taskbar show, at a readable pace - one
    // value for all three (GcRunPace; UI thread)
    CSalGitPaced<std::wstring> ShownPhase, ShownDetail;
    CSalGitPaced<int> ShownPct; // the bar and its percent (-1 = the activity bar)
    CSalGitBarPace Bar;         // the step's bar across Git's phases, never back
    unsigned long long ShownAt = 0; // 503 (FR-008): when its window was first shown (0 = never)

private:
    mutable std::mutex Lock;
    CGcRunSnap Snap;
    CSalGitOutputBuffer Out;
    std::vector<bool> ErrIsMessage;
};

// the title, class and notes of a job's step, by its arguments (contracts/git-steps.md §2); 'repo'
// gives the names (current branch, upstream); 'jobClass' = gccWrite makes every step a write
CGcRunStep GcMakeRunStep(const std::vector<std::wstring>& args, CGcClass jobClass, const CGcTabRepo* repo, int opId);
// the icon of an operation (review N4)
int GcOpIcon(int opId);
// the heading name of an operation (review S18: menu names where IDS_OP_* is generic)
std::wstring GcOpHeading(int opId);

// --- the window ---

#define GC_PW_HEADING 4510
#define GC_PW_SUB 4511
#define GC_PW_PHASE 4512
#define GC_PW_BAR 4513
#define GC_PW_DETAIL 4514
#define GC_PW_ELAPSED 4515
#define GC_PW_NOTE 4516
#define GC_PW_OUTPUT 4517
#define GC_PW_STEP0 4520 // 4520 - 4539: step rows
#define GC_PW_BTN_OUTPUT 4540
#define GC_PW_BTN_COPY 4541
#define GC_PW_BTN_GOTO 4542
// (4543: 451's Run in Background, removed by 461 FR-020)
#define GC_PW_BTN_CANCEL 4544
#define GC_PW_BTN_CLOSE 4545
#define GC_PW_BTN_SIGNIN 4546 // 457: a sign-in failure: the repository's Sign-In dialog
#define GC_PW_MAXROWS 8 // step rows shown (leading done rows folded, review N5)

class CGcProgressWnd
{
public:
    // creates the window hidden; NULL on failure
    static CGcProgressWnd* Create(CGcFrame* frame, std::shared_ptr<CGcOpRun> run);
    HWND Hwnd = NULL;
    std::shared_ptr<CGcOpRun> Run;
    CGcFrame* Frame = nullptr;

    // shows the run's state (from the timer, about 10 times a second)
    void Update();
    // visible without activation (S10: never above another application)
    void ShowNoActivate();
    void Hide();
    void Activate(); // the user asked for it (Details, View > Operation Progress)
    void ExpandOutputAtMessage();
    bool IsVisible() const { return Hwnd != NULL && IsWindowVisible(Hwnd); }
    // 503 (FR-008): the ended window of a quick success stays its minimum time - disabled, nothing
    // more to do in it; the Git window destroys it (CGcFrame::EndLingers)
    void Linger();
    // a window of a process of the job (a sign-in prompt, a hook's dialog), NULL = none (D8)
    HWND WaitWindow = NULL;
    void OnThemeChanged();

private:
    CGcProgressWnd() = default;
    static INT_PTR CALLBACK DlgProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    INT_PTR Proc(UINT msg, WPARAM wParam, LPARAM lParam);
    void CreateControls();
    void Layout();
    void SetText(int id, const std::wstring& text);
    void Announce(const std::wstring& text);
    void PaintStepGlyph(HDC dc, const RECT& r, CGcStepState s);
    int DlgDip(int v) const;
    void UpdateFonts();
    void OnCommand(int id);
    void SetOutputText();

    UINT Dpi = 96;
    // feature 570: the text of the window - that of Windows, smaller only where the window would not fit its screen
    int Points = 0, WantPoints = 0;
    UINT PointsDpi = 0;
    HFONT BoldFont = NULL, MonoFont = NULL;
    bool Expanded = false;
    std::wstring Title;    // the title set
    int Loops = 0;         // its modal loops running (GcModalEnter, rule 143)
    int IconKey = -1;      // 457 (US2): the heading icon painted last - repainted only when it changes
    std::map<int, RECT> Placed; // 457 (US2): where Layout put each control (a layout that moved nothing paints nothing)
    HWND Tip = NULL;       // the window's tooltip (owned by the window)
    std::wstring LaidNote; // the note Layout measured (Update lays out again when it changes)
    int FixedH = 0; // WantH without the output
    int WantW = 0; // the width Layout gave (WM_GETMINMAXINFO: a DPI change must not keep the old one, review 451)
    int WantH = 0; // the window height Layout gave (WM_GETMINMAXINFO keeps it while the output is hidden)
    bool Ended = false;   // the layout of the ended state
    bool CloseFocusPending = false; // the end's focus on Close is still owed (given at the next activation)
    bool Laid = false;
    int RowCount = 0;     // step rows shown
    int FoldedDone = 0;   // leading done rows folded into "Steps 1-n done"
    std::vector<int> RowStep; // step index of each row (-1 = the fold row)
    std::vector<CGcStepState> RowState;
    unsigned ShownOutGen = (unsigned)-1;
    bool UserScrolled = false;
    bool Tracking = false;
    int OutputLinesDip = 160;
    std::map<int, std::wstring> Texts; // the texts set (no flicker on equal updates)
    int BarShown = -2;                 // 503: the bar's value set last (-1 = activity, -2 = none yet)
    bool Lingering = false;            // 503: Linger() - an ended success shown its minimum time
    bool LiveRegionSet = false;
};

// the frame's command: a run's window was asked for (Details, the menu)
void GcProgressShowRun(CGcFrame* f, const std::shared_ptr<CGcOpRun>& run, bool activate);

// 503: feeds the run's pace (its phase, bar and detail) at 'now'; nothing after the end
void GcRunPace(CGcOpRun& r, unsigned long long now);

// 461 (FR-007): the run whose follow-up questions are asked now (GcRunJob sets it around the job's
// After on the Git window's thread); a box or a form shown meanwhile marks it Asked
extern thread_local CGcOpRun* GcAskingRun;
void GcNoteQuestion();

// 461 (FR-007, review 1 MUST-2): the tab whose operation is started now by the answer to a question
// of its previous run (merge / rebase after the pull's question, Pull or force push after a refused
// push, checkout after "stash first?"); those starts are posted and run after the run's end, so the
// code that asked marks the start: BeginOp of that tab marks the new run Asked
extern thread_local int GcFollowUpTab;
class CGcFollowUp
{
public:
    explicit CGcFollowUp(int tabId) : Old(GcFollowUpTab) { GcFollowUpTab = tabId; }
    ~CGcFollowUp() { GcFollowUpTab = Old; }
    CGcFollowUp(const CGcFollowUp&) = delete;
    CGcFollowUp& operator=(const CGcFollowUp&) = delete;

private:
    int Old;
};
