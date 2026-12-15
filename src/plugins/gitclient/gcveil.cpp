// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcveil.cpp - feature 461 (specs/461-git-progress-autoclose): the repository of a running
// operation, or of a result not closed yet, is locked - its views take no input, its commands are
// off, a veil covers them from 0.3 s and the progress window sits above it (FR-018 - FR-024).

#include "precomp.h"
#include "gcframe.h"
#include "gcdiffwnd.h"

// ---------------------------------------------------------------------------
// CGcVeil

bool CGcVeil::CreateVeil(HWND parent)
{
    if (HWindow != NULL)
        return true;
    // WS_EX_LAYERED on a child: Windows 8 and later (the manifest declares Windows 10 / 11); the
    // views beneath paint as always - the veil is composed over them at its alpha
    if (CGcWnd::Create(GC_WIDGET_CLASS, WS_CHILD | WS_CLIPSIBLINGS, WS_EX_LAYERED | WS_EX_NOPARENTNOTIFY, parent, 0) == NULL)
        return false;
    OnThemeChanged();
    return true;
}

COLORREF CGcVeil::Color() const
{
    const CGcPalette& p = GcPal();
    if (p.HC())
        return GetSysColor(COLOR_WINDOW);
    return p.Dark() ? p.BgContent : RGB(0xFF, 0xFF, 0xFF);
}

// its own visibility (not its parent's: a hidden diff window keeps its veil's state)
static bool GcVeilVisible(HWND h)
{
    return h != NULL && (GetWindowLongPtrW(h, GWL_STYLE) & WS_VISIBLE) != 0;
}

int CGcVeil::FullAlpha() const
{
    // Light: lightened (white over the views), Dark: dimmed (the content colour over them), High
    // Contrast: the system's window colour, more opaque (FR-019)
    return GcPal().HC() ? 170 : 150;
}

void CGcVeil::OnThemeChanged()
{
    if (HWindow == NULL)
        return;
    if (FadeMs == 0) // (a fade running ends at the new value: StepFade asks FullAlpha)
    {
        Alpha = Target ? FullAlpha() : 0;
        SetLayeredWindowAttributes(HWindow, 0, (BYTE)Alpha, LWA_ALPHA);
    }
    InvalidateRect(HWindow, NULL, TRUE);
}

// 503: the opacity goes from where it is to 'to' (0 or FullAlpha); a fade running is turned from
// where it is now - never a jump
void CGcVeil::FadeTo(int to)
{
    if (HWindow == NULL)
        return;
    unsigned long long dur = to > Alpha ? SALGIT_VEIL_FADE_IN_MS : SALGIT_VEIL_FADE_OUT_MS;
    if (!GcAnimationsOn() || to == Alpha)
        dur = 0;
    FadeFrom = Alpha;
    FadeGoal = to;
    FadeStart = GetTickCount64();
    FadeMs = dur;
    if (dur != 0)
        SetTimer(HWindow, 1, 15, NULL);
    StepFade();
}

void CGcVeil::StepFade()
{
    unsigned long long el = GetTickCount64() - FadeStart;
    int goal = FadeGoal != 0 ? FullAlpha() : 0;
    int a = SalGitFadeAlpha(FadeFrom, goal, el, FadeMs);
    if (a != Alpha || FadeMs == 0 || el >= FadeMs)
    {
        Alpha = a;
        SetLayeredWindowAttributes(HWindow, 0, (BYTE)Alpha, LWA_ALPHA);
    }
    if (FadeMs == 0 || el >= FadeMs)
    {
        if (FadeMs != 0)
            KillTimer(HWindow, 1);
        FadeMs = 0;
        if (goal == 0 && GcVeilVisible(HWindow))
            ShowWindow(HWindow, SW_HIDE); // gone out
    }
}

void CGcVeil::Place(const RECT& r, bool show)
{
    if (HWindow == NULL)
        return;
    if (!show || r.right <= r.left || r.bottom <= r.top)
    {
        Hide();
        return;
    }
    bool moved = !EqualRect(&Where, &r);
    Where = r;
    bool coming = !Target;
    Target = true;
    // (the frame lets a held veil's clicks through: SetBlocking; a re-placing of a shown veil -
    // Layout during the held second - keeps that, review 2)
    if (coming)
        Blocking = true;
    if (!GcVeilVisible(HWindow))
    {
        // (503) it comes in from nothing: transparent before it is shown
        Alpha = 0;
        FadeMs = 0;
        SetLayeredWindowAttributes(HWindow, 0, 0, LWA_ALPHA);
    }
    // at the top of its siblings (a view shown later is created or raised under it, Layout)
    UINT flags = SWP_NOACTIVATE | SWP_SHOWWINDOW | (moved ? 0 : SWP_NOMOVE | SWP_NOSIZE);
    if (!GcVeilVisible(HWindow) || moved || GetWindow(GetParent(HWindow), GW_CHILD) != HWindow)
        SetWindowPos(HWindow, HWND_TOP, r.left, r.top, r.right - r.left, r.bottom - r.top, flags);
    if (coming)
        FadeTo(FullAlpha());
}

void CGcVeil::Hide()
{
    if (HWindow == NULL)
        return;
    Blocking = false; // (a veil going out never eats a click)
    if (!Target)
        return;
    Target = false;
    if (GcVeilVisible(HWindow))
        FadeTo(0); // hidden at the fade's end
}

LRESULT CGcVeil::WndProc(UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(HWindow, &ps);
        RECT rc;
        GetClientRect(HWindow, &rc);
        HBRUSH b = CreateSolidBrush(Color());
        FillRect(dc, &rc, b);
        DeleteObject(b);
        EndPaint(HWindow, &ps);
        return 0;
    }
    case WM_TIMER:
        if (wParam == 1)
        {
            StepFade();
            return 0;
        }
        break;
    case WM_NCHITTEST:
        // 503: held after the lock (its minimum time) or going out: the views beneath get the mouse
        if (!Blocking)
            return HTTRANSPARENT;
        break;
    case WM_MOUSEACTIVATE:
        return MA_ACTIVATEANDEAT; // a click activates the window, nothing beneath gets it
    case WM_SETCURSOR:
        SetCursor(LoadCursor(NULL, IDC_ARROW));
        return TRUE;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONDBLCLK:
    case WM_RBUTTONUP:
    case WM_MBUTTONDOWN:
    case WM_MOUSEWHEEL:
    case WM_MOUSEHWHEEL:
    case WM_CONTEXTMENU:
        return 0; // eaten (FR-018)
    }
    return CGcWnd::WndProc(msg, wParam, lParam);
}

// ---------------------------------------------------------------------------
// the frame's side

bool CGcFrame::RepoLocked(const CGcTabRepo* repo) const
{
    if (repo == nullptr)
        return false;
    return SalGitRunLocks(repo->BusyOp != 0, repo->Run != nullptr, repo->Run != nullptr && repo->Run->Acknowledged);
}

bool CGcFrame::StartOp(CGcTabRepo* repo, const std::function<bool()>& start)
{
    // 461 FR-024: an operation begun while the tab's background fetch runs starts when it ends
    // (BeginOp stopped it; its completion calls the start)
    if (repo != nullptr && repo->Run && repo->Run->WaitingBg && repo->BgFetching)
    {
        repo->DeferredStart = start;
        TickRuns(); // (the window says it waits)
        return true;
    }
    if (repo != nullptr && repo->Run)
        repo->Run->WaitingBg = false;
    return start(); // false: no worker (the run says why)
}

bool CGcFrame::UpdateLock(unsigned long long now)
{
    bool timer = false;
    CGcTabRepo* active = Repo();
    bool activeLocked = false, activeVeil = false;
    for (auto& t : Tabs)
    {
        CGcTabRepo* repo = t.get();
        bool locked = RepoLocked(repo);
        const std::shared_ptr<CGcOpRun>& run = repo->Run;
        // (BeginOp: BusyOp is set before the new run replaces the ended one - the veil waits for the
        // new run's 0.3 s, no flash of the old result's veil; review 1 SHOULD-3)
        bool stale = run && repo->BusyOp != 0 && SalGitRunEnded(run->State);
        bool ended = run && !stale && SalGitRunEnded(run->State);
        bool held = run && !stale && run->Held;
        unsigned long long start = run && !stale ? run->StartTick : now;
        // the diff windows of the repository: the same lock and veil (FR-023)
        bool veil = SalGitVeilWanted(locked, true, false, ended, held, now, start);
        if (locked && !veil)
            timer = true; // the veil comes at 0.3 s
        GcDiffWindowsLock(repo->Id, locked, veil);
        if (repo == active)
        {
            activeLocked = locked;
            // (kept while the window is minimised: it is there at once when the window is restored)
            activeVeil = SalGitVeilWanted(locked, true, false, ended, held, now, start);
        }
    }
    // 503 (FR-009, FR-010): a veil once shown stays a second at least - held after the lock it lets
    // the mouse through; it belongs to the active tab (another tab starts again)
    int tab = active != nullptr ? active->Id : 0;
    if (tab != VeilTab)
    {
        VeilTab = tab;
        VeilHold.Reset();
    }
    bool veilOn = VeilHold.Step(activeVeil, now);
    if (VeilHold.Holding(activeVeil, now))
        timer = true; // (the hold's end)
    if (veilOn)
    {
        if (Veil.HWindow == NULL)
            Veil.CreateVeil(HWindow);
        Veil.Place(VeilRect, true);
        Veil.SetBlocking(activeLocked);
    }
    else
        Veil.Hide();
    // the toolbar's and the commit bar's look follows the veil (503: no grey flash of a quick
    // operation; the commands of a locked repository are refused all the same - OnCommand)
    if (veilOn != LockShown)
    {
        // (the menus ask CmdEnabled when they open)
        LockShown = veilOn;
        UpdateToolbar();
        UpdateCommitBar();
    }
    // the status bar's "<op> finished." after an auto-close (FR-025)
    bool note = active != nullptr && active->Run && !activeLocked &&
                SalGitDoneNoteWanted(active->Run->AutoClosed, true, now, active->Run->EndTick);
    if (note != DoneNoteShown)
    {
        DoneNoteShown = note;
        UpdateStatusBar();
    }
    if (note)
        timer = true; // (the note's end)
    // the state for the GUI probes (specs/461-git-progress-autoclose/probe): window properties only
    SetPropW(HWindow, L"TcGit.Locked", (HANDLE)(INT_PTR)(activeLocked ? 1 : 0));
    SetPropW(HWindow, L"TcGit.Veil", (HANDLE)(INT_PTR)(Veil.IsShown() ? 1 : 0));
    SetPropW(HWindow, L"TcGit.DoneNote", (HANDLE)(INT_PTR)(DoneNoteShown ? 1 : 0));
    // 503 (specs/503-git-ui-smooth/contracts/smooth-feedback.md): the toolbar's locked look and the
    // active tab's stale state; Seam503 tells a probe that the build has them
    SetPropW(HWindow, L"TcGit.Seam503", (HANDLE)1);
    SetPropW(HWindow, L"TcGit.TbLocked", (HANDLE)(INT_PTR)(LockShown ? 1 : 0));
    SetPropW(HWindow, L"TcGit.Stale", (HANDLE)(INT_PTR)(active != nullptr && active->Stale ? 1 : 0));
    return timer;
}

static bool GcLockIsKey(UINT m)
{
    return m == WM_KEYDOWN || m == WM_KEYUP || m == WM_CHAR || m == WM_DEADCHAR || m == WM_SYSKEYDOWN || m == WM_SYSKEYUP ||
           m == WM_SYSCHAR || m == WM_SYSDEADCHAR || m == WM_UNICHAR;
}

static bool GcLockIsSysKey(UINT m)
{
    return m == WM_SYSKEYDOWN || m == WM_SYSKEYUP || m == WM_SYSCHAR || m == WM_SYSDEADCHAR;
}

// a system key that passes the lock: Alt, Alt+F4, Alt+Space, F10 (the menu) - not Shift+F10, the
// focused view's context menu (review 1 MUST-1)
static bool GcLockSysKeyPasses(const MSG* msg)
{
    if (!GcLockIsSysKey(msg->message))
        return false;
    if ((msg->message == WM_SYSKEYDOWN || msg->message == WM_SYSKEYUP) && msg->wParam == VK_F10 &&
        (GetKeyState(VK_SHIFT) & 0x8000) != 0)
        return false;
    return true;
}

bool CGcFrame::LockFilter(MSG* msg)
{
    UINT m = msg->message;
    bool key = GcLockIsKey(m);
    bool mouse = m >= WM_MOUSEFIRST && m <= WM_MOUSELAST; // client mouse only: never the caption, the frame
    if ((!key && !mouse) || msg->hwnd == NULL)
        return false;
    // the target's top-level window and the child of it that holds the target
    HWND top = msg->hwnd, direct = NULL;
    while (top != NULL && (GetWindowLongPtrW(top, GWL_STYLE) & WS_CHILD) != 0)
    {
        direct = top;
        top = GetParent(top);
    }
    if (top == NULL)
        return false;
    // a control that holds the capture since before the lock ends its drag (its button-up included)
    if (mouse && GetCapture() == msg->hwnd)
        return false;
    if (top == HWindow)
    {
        CGcTabRepo* repo = Repo();
        if (repo == nullptr || !RepoLocked(repo))
            return false;
        bool locked;
        if (direct == NULL)
        {
            // the window's own client area: the splitters between the views
            if (mouse)
            {
                POINT pt = {GET_X_LPARAM(msg->lParam), GET_Y_LPARAM(msg->lParam)};
                if (m == WM_MOUSEWHEEL || m == WM_MOUSEHWHEEL)
                    ScreenToClient(HWindow, &pt);
                locked = PtInRect(&VeilRect, pt) != FALSE;
            }
            else
                locked = true;
        }
        else
            // free: the tab strip, the toolbar (its commands ask CmdEnabled), the status bar, the
            // progress strip, the veil (FR-022)
            locked = direct != TabStrip.HWindow && direct != Toolbar.HWindow && direct != StatusBar.HWindow &&
                     direct != ProgressBar.HWindow && direct != Veil.HWindow && direct != Welcome.HWindow;
        if (!locked)
            return false;
        if (mouse)
            return true; // eaten: no click, no wheel, no hover reaches a locked view (FR-018)
        if ((m == WM_KEYDOWN || m == WM_SYSKEYDOWN) && Accel != NULL)
        {
            // the window's keys first: Ctrl+Tab, F6, Ctrl+W, ... - OnCommand refuses those acting
            // on the repository (CmdEnabled)
            MSG k = *msg;
            if (TranslateAcceleratorW(HWindow, Accel, &k))
                return true;
        }
        // Alt and Alt+F4 open the menu or close the window; anything else for the view is eaten
        return !GcLockSysKeyPasses(msg);
    }
    // a diff window of a locked repository (FR-023): moved, minimised and closed (Esc too), nothing else
    if (GcDiffWindowLocked(top))
    {
        if (mouse)
            return true;
        if (GcLockSysKeyPasses(msg))
            return false;
        if ((m == WM_KEYDOWN || m == WM_KEYUP) && msg->wParam == VK_ESCAPE)
            return false;
        return true;
    }
    return false;
}
