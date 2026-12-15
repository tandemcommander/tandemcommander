---
title: Git Client UI is not smooth: the progress window flickers and the window flashes
type: bug
status: in-progress
severity: 3
area: git-client
source: manual
who: agent
created: 2026-12-15
updated: 2026-12-15
verified: 2026-12-15 bf4aca21
effort: L
feature: 503
related: []
depends-on: []
reason: -
---

# Git Client UI is not smooth: the progress window flickers and the window flashes

## Problem

The maintainer sees the Git Client "blink" during everyday use: the progress window of an
operation flickers while it updates, and several parts of the Git window appear and disappear for
a fraction of a second. Nothing is wrong functionally, but the UI feels nervous instead of smooth.
The goal of this item is a calm, smooth user experience: no visible repaint flicker and no element
that flashes on and off faster than a person can read it.

Three groups of causes were found by reading the code (not measured yet):

**A. Repaint flicker inside the progress window** (`CGcProgressWnd`). It is a plain dialog of
standard controls painted straight to the screen, unlike the rest of the Git Client, which paints
through a memory buffer (`CGcBuffer`: the band, the lists, the diff).

1. The progress bar's own painting (`GcPwBarSubclass`) fills the whole bar with the dialog
   background, then draws the track and the fill with GDI+ - three layers directly on the screen
   DC. In marquee mode the control repaints every 30 ms; in determinate mode it repaints at every
   100 ms tick even without a change, because `PBM_SETRANGE32` and `PBM_SETPOS` are sent each tick.
2. The phase, percent and detail lines (counts, amount, rate) change up to ten times a second; each
   change is `SetWindowTextW` plus `InvalidateRect(..., TRUE)` - erase and redraw of a static.
3. Any layout change (a control moved, shown or hidden) calls
   `RedrawWindow(RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN)` - the whole window erased and
   painted again.

Feature 457 fixed the flicker of the *ended* (failure) view only (`WS_CLIPCHILDREN`, repaint only
on change); the running state, where things change most, was not touched.

**B. Things that appear and disappear too quickly.**

4. A short operation flashes the whole progress window: it appears after 300 ms
   (`SALGIT_WINDOW_DELAY_MS`) and a clean success closes it at once at the end - an operation of
   0.4 s shows it for about 100 ms. There is no minimum time a window stays once shown.
5. The veil over the Git window's views (461) appears after 300 ms and disappears at the end at
   once, with no transition; a large area changes brightness twice - likely the most visible flash.
6. The toolbar greys out and lights up again for every operation, even the shortest: the lock is
   on from the start (`UpdateLock` -> `UpdateToolbar`), not after 300 ms like the veil.
7. The progress strip at the bottom of the Git window appears after 400 ms
   (`SALGIT_STRIP_DELAY_MS`) and disappears at the end; each time the Git window lays out again and
   the views jump up and down.
8. The progress window's height jumps: the "cannot be cancelled" note appears after 1 s of a write
   step and goes again, the *Go To* button comes and goes, and the end hides the phase, bar and
   detail; each time the window resizes and repaints whole (point 3).
9. The bar and the phase change too fast: Git reports per phase (counting, compressing, receiving,
   resolving), each 0-100 %, so the bar jumps 100 % -> 0 % -> 100 % and switches between marquee
   and determinate; a short phase's name is visible for a fraction of a second.

**C. The "repository changed, press F5" banner flashes when the window is activated.**

10. When the repository changes while the Git window is not in front, `OnFsChange` sets
    `Stale = true` and calls `UpdateBanner()` at once, so the info banner
    "The repository changed. Press F5 to refresh." is ready before the user comes back. With
    *AutoRefresh* on (the default), activating the window starts `Refresh` by itself, but the banner
    goes only when the refresh has read Git's state (`UpdateBanner` at its completion) - it is
    visible for hundreds of milliseconds and its band moves the views down and back. The same
    happens on switching to a tab that changed in the background (the tab activation paints the
    banner, then refreshes) and after a background fetch of an inactive tab. With *AutoRefresh* on,
    the banner only disturbs: the refresh happens anyway.

## Evidence

Measured at `0ae0af8a` (code reading only; no probe, no screen recording yet):

- `src/plugins/gitclient/gcprogress.cpp:776-821` `GcPwBarSubclass` - `WM_ERASEBKGND` returns 1,
  `WM_PAINT` does `FillRect` of the background, then `GcRoundRect` (GDI+) of the track and of the
  fill, all on the screen DC; marquee position from `GetTickCount64() / 12`.
- `gcprogress.cpp:1279-1290` `CGcProgressWnd::Update` - `PBM_SETMARQUEE, marquee, 30`;
  `PBM_SETRANGE32` and `PBM_SETPOS` sent at every tick of the 100 ms timer
  (`CGcFrame::TickRuns`, `SetTimer(..., GC_TIMER_PROGRESS, 100 / 1000)`).
- `gcprogress.cpp:891-903` `CGcProgressWnd::SetText` - `SetWindowTextW` + `InvalidateRect(c, NULL, TRUE)`;
  `Update` calls it for the phase, the percent (`GC_PW_PHASE + 6`), the detail (`GcPwDetail`: counts,
  amount, rate) and the elapsed time at every tick.
- `gcprogress.cpp:905-1107` `CGcProgressWnd::Layout` - `SetWindowPos` to the new height, then
  `RedrawWindow(Hwnd, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN)` when anything moved
  (line 1106); `Update` lays out again when the note changes (line 1198), at the end (line 1177) and
  when the *Go To* button's visibility changes.
- `gcprogress.cpp:575-578` `GcPwNote` - the write note appears only after 1 s of writing
  (`GetTickCount64() - s.WriteSince < 1000`).
- `src/common/salgitprogress.h:592-593` `SALGIT_STRIP_DELAY_MS 400`, `SALGIT_WINDOW_DELAY_MS 300`;
  `SalGitWindowWanted` (window from 300 ms; a clean success not `Kept` is not wanted at the end);
  `salgitprogress.h:691` `SalGitVeilWanted` (veil from 300 ms, off at the end).
- `src/plugins/gitclient/gcveil.cpp:46-67` `CGcVeil::Place` / `Hide` - `SWP_SHOWWINDOW` /
  `SW_HIDE`, a constant alpha (150 / 170), no fade; `gcveil.cpp:131-188` `CGcFrame::UpdateLock` -
  `UpdateToolbar()` on every lock change (line 171), the lock on from the operation's start
  (`SalGitRunLocks`).
- `gcprogress.cpp:2334-2543` `CGcFrame::UpdateProgressStrip` - `ShowWindow(ProgressBar.HWindow, SW_HIDE)`
  + `Layout()` (line 2454) and `SW_SHOWNA` + `Layout()` at the end of the function.
- `src/plugins/gitclient/gcframe.cpp:1186-1199` `CGcFrame::OnFsChange` - `t->Stale = true` when the
  window is not in front, then `UpdateBanner()`; `gcframe.cpp:2818-2822` `UpdateBanner` - the
  `IDS_B_STALE` banner with a Refresh button whenever `repo->Stale`;
  `gcframe.cpp:3650-3654` `WM_ACTIVATE` - `Refresh(r, false)` when `Stale` and `AutoRefresh`;
  `gcframe.cpp:2092-2098` the tab activation calls `UpdateBanner()` before `Refresh`;
  `gcframe.cpp:3161` a background fetch of an inactive tab sets `Stale`; `Refresh` clears `Stale`
  at its start but calls `UpdateBanner()` only when the read completes.
- `specs/FEATURE-HISTORY.md` entry 457: `WS_CLIPCHILDREN` plus repaint-only-on-change stopped the
  flicker of the failure view; probe `specs/457-git-sign-in-credentials/probe/flicker.ps1` counted
  the repaints of the ended view only.

## Expected

The Git Client's operation feedback is calm and smooth:

- the progress window paints without visible flicker in every state (running, marquee,
  determinate, stopping, ended), in Light, Dark and High Contrast;
- the bar moves steadily: no jumps back to 0 % between Git's phases, no rapid marquee /
  determinate switching; texts change at a readable pace (a phase stays visible long enough to
  read);
- nothing appears for only a fraction of a second: the progress window, the veil, the strip and
  the toolbar's disabled state either do not show for a quick operation at all, or stay long
  enough to read once shown, and appear / go without a hard jump;
- the progress window does not resize back and forth during a run;
- with *AutoRefresh* on, the "repository changed, press F5" banner is not shown (the refresh runs
  by itself on activation or tab switch); with *AutoRefresh* off it stays as today;
- what 451, 457 and 461 decided keeps working (the delays' purpose, the lock, the veil's
  input blocking, screen-reader announcements, the failure view, the probes of those features).

## Decisions

- The fix is tested several times, independently, for smooth repainting of the Git Client's windows (the progress window, the veil, the strip, the banner): repeated measurements of the repaints and of the visibility timeline before and after the fix, each confirmed by an independent check (a separate agent or a separate probe run) - the maintainer wants proof that the windows repaint smoothly, not one passing run (2026-12-15)

## Approach

Suggested by the analysis, to be measured first:

- Measure before changing: a probe in the style of 457 `flicker.ps1` that counts repaints of the
  progress window, the bar and the strip during a running operation, and records the timeline of
  the window, veil, strip and banner visibility (the window properties `TcGit.*` exist) for a
  short (< 1 s) and a long operation; the visual result itself needs a person with a screen
  recording (release checklist).
- Paint the progress window through a buffer: one custom paint via `CGcBuffer`, or at least
  `WS_EX_COMPOSITED` on the dialog; paint the bar through a buffer and only when its value
  changes (no `PBM_SETRANGE32` each tick).
- Throttle: detail and percent at most about four times a second; a minimum dwell for a phase's
  name; one monotonic overall bar across Git's phases (or hysteresis), no marquee / determinate
  flapping.
- Minimum visible time (or a longer delay) for the window, the veil and the strip, a short fade of
  the veil (`SetLayeredWindowAttributes` alpha steps), the toolbar disabled together with the
  veil, not at the start.
- A stable progress window height (reserve the note's line, or change the height once).
- `UpdateBanner`: no `IDS_B_STALE` banner while *AutoRefresh* is on; check that a refresh deferred
  by `BusyOp` still runs after the operation, otherwise the user would lose the only hint.

## Notes

Severity 3: cosmetic band (layout, visual behaviour; every function works) with a wide reach -
every Git operation and every return to the window. The maintainer placed it first in *Next*
(2026-12-15). Recorded from the maintainer's report and the code analysis in the same
conversation; the causes are read from the code, not yet measured - the run should measure first
(the maintainer: "zatím pouze zjišťuj a analyzuj" for the analysis, then "smooth behaviour from
the user's point of view" as the goal).

## Log

- 2026-12-15 — created (source manual)
- 2026-12-15 — moved to Next position 1
- 2026-12-15 — added to Decisions
- 2026-12-15 — verified at bf4aca21: still present at bf4aca21: probe503 on the HEAD build - window/veil/strip shown 0.5-0.8 s for a 1 s pull, views jump, banner flashes ~0.45 s, percent/detail 7.5 changes/s, bar back-jump 99, a phase shown 94 ms
- 2026-12-15 — run started, feature 503
