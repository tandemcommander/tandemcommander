# Fix log: 461 - the Git Client's progress window, its auto-close and the repository lock

## Baseline (2026-12-10, before the change)

- Investigation of the maintainer's report ("after a Pull the window sometimes closes by itself,
  sometimes stays"): `research/investigation-2026-12-10.md`, measurement on the hidden desktop
  `research/measure-2026-12-10/` (4 runs, `raw_results_run*.txt`). The 451 rule closed a success
  only when it had been visible >= 1.5 s, the pointer was not over it and nothing had been
  "interacted" (focus, scroll, move, expand); a run under 1.5 s never showed a window; a sign-in
  question owned by the window activated it (= interaction). That is the negative control: the
  same clean pull ended kept or closed depending on the pointer and the timing.
- `build.cmd` Debug x64 clean; `saltests` 657,571 checks, 0 failed (460 state).

## Implementation

- Pure rules in `src/common/salgitprogress.h`: `SalGitSuccessKept`, `SalGitRanLong`,
  `SalGitWindowWanted` (0.3 s, Kept), `SalGitStripWanted` (no success band), `SalGitRunLocks`,
  `SalGitVeilWanted`, `SalGitDoneNoteWanted`; removed `SALGIT_DONE_SHOW_MS`, `SALGIT_BAND_NOTE_MS`.
  Checks in `src/saltests/git451_tests.inc` (all 16 combinations of SuccessKept, timing edges, a
  clock before the start).
- `gcprogress.*`: run fields `Asked`, `Kept`, `AutoClosed`, `WaitingBg` replace `VisibleSince`,
  `WasVisible`, `UserHidden`, `Interacted`, `Hover`; *Run in Background* removed (id 4543
  retired); Cancel is the default while running; Esc / the close box act only after the end;
  `FinishRun` decides the end once (`SalGitSuccessKept`) and acknowledges a clean success at once.
- Questions mark the run: `GcAskingRun` around `j.After` (gcops), `GcNoteQuestion` in
  `CGcForm::Show` and `CGcFrame::Box`, Git's own window found by the WaitWindow search, the sign-in
  question (`GcSiOwner`, now always owned by the Git window - owned by the progress window it
  activated it and the window came above the question when it closed). A follow-up operation
  started by a question inherits `Asked` (`BeginOp`).
- Lock (`gcveil.*`): `CGcFrame::LockFilter` in the frame's message loop drops mouse and keys for
  the locked views (accelerators first: Ctrl+Tab, F6, Ctrl+W go to `OnCommand`), `CmdEnabled`
  refuses repository commands of a locked repository (CM_CLOSETAB once ended), `OnCommand` beeps;
  a layered child veil over the views from 0.3 s (Light white / Dark BgContent at alpha 150, HC
  COLOR_WINDOW at 170); diff windows of the repository get their own veil and drop input except
  the non-client area and Esc (`GcDiffWindowsLock`, `GcDiffWindowLocked`).
- Background fetch: `BeginOp` cancels it and the run waits (`StartOp` / `DeferredStart`, phase
  text `IDS_PW_WAITBG`); its completion starts the waiting operation; no "busy" box.
- Status bar: "✓ <op> finished." for 4 s after an auto-close (`DoneNoteShown`); a tab whose kept
  result / cancel waits shows the Info icon and `IDS_PW_TABWAITS`.
- Options: `AutoCloseProgress` (default on) replaces `ShowProgressWindow` (the old value is not
  read: its meaning - "do not show a window for long operations" - is gone).
- Strings: new 1792-1797 (`IDS_PW_WAITBG`, `IDS_PW_KEPT_OPTION`, `IDS_PW_KEPT_ASKED`,
  `IDS_PW_TABWAITS`, `IDS_G_O_AUTOCLOSE`, `IDS_G_O_AUTOCLOSE_HINT`) in the free bundle 1792;
  removed `IDS_PW_BG_TIP` 1834, `IDS_PW_SHOWMSG` 1893, `IDS_G_O_PROGRESSWND(_HINT)` 1895-1896,
  `IDS_PW_BTN_BG` 1950; `CM_B_SHOWMSG` kept reserved, its handler removed.

## Findings on the way (fixed here)

1. (sev 4) A progress window closed by the auto-close while its own move / size loop or system
   menu, or any box or menu of the thread, was open would have been destroyed inside that loop
   (rule 143). `AckRun` now hides it and queues it (`PwDestroyLater`); `TickRuns` destroys it once
   `GcModalDepth` is 0. The first draft deferred only the window's own loops - replaced by the
   general rule.
2. (sev 3) The veil followed `IsIconic`: restored from the taskbar the views showed unveiled for a
   timer tick. The veil now stays while the window is minimised.

## Build and tests

- `build.cmd` Debug x64: 0 errors, no new warnings (the pre-existing LNK4198 / LNK4075 only).
- `saltests`: 657,597 checks, 0 failed.
- `tools/check_encoding.py`: TOTAL 0.
- clang-format applied to every changed source.

## Review 1 (independent agent, refute-first, 2026-12-10)

The first launch of the review and probe agents failed on an account error of the tool (no
result); the review ran again. Findings and what was done:

1. MUST (sev 5) - the lock leaked through Shift+F10: F10 arrives as `WM_SYSKEYDOWN`, which the
   filter let pass; in a diff window `DefWindowProc` turned it into `WM_CONTEXTMENU` (Stage /
   Unstage / Discard lines -> `GcRunJob` -> `BeginOp` acknowledged the shown result). A dialog's
   own loop (Options open) skips the frame's filter altogether. Fixed: Shift+F10 no longer passes
   (`GcLockSysKeyPasses`); `CGcDiffWnd::ApplySel` and its `WM_CONTEXTMENU` refuse while `Locked`.
   Probe row R14 (posted `WM_CONTEXTMENU`, negative control after the end).
2. MUST (sev 5) - a follow-up never inherited `Asked`: every start the answer to a question makes
   (merge / rebase after the pull's question, Pull / force push after a refused push, checkout
   after "stash first?", the stash pop after Cancel) is posted and runs after `FinishRun` cleared
   `Held`, so the merge's window closed at once (FR-007). Fixed: `CGcFollowUp(tabId)` around those
   starts, `BeginOp` marks the new run `Asked` (`GcFollowUpTab`). Probe row R13.
3. SHOULD (sev 4) - `BeginOp` set `BusyOp` and called `AckRun` on the tab's old, already
   acknowledged run: `UpdateLock` saw the old run as ended and showed the veil for one handler
   (a possible flash). Fixed: the old run does not count while `BusyOp` is set (`stale`), and an
   acknowledged run is not acknowledged again.
4. (sev 3) A handled failure set `Acknowledged` directly: its hidden window lived until the next
   operation. Fixed: `AckRun`.
5. (sev 3) Commit + Push: a kept commit result (a hook's message, the option off) is closed when
   the posted push starts (451 S13: a new operation of the tab closes the previous result). Kept
   as it is - the push's own window follows at once; recorded as a limit.
6. (sev 3) Cancelling the background fetch ends `git fetch` through the job object; a kill during
   its ref update could leave a `*.lock`. Narrow, background fetch off by default; the waiting
   operation then fails with Git's own message (no data lost). Recorded as a limit.
7. (sev 2) `GcRunJob` returned true even when no worker could start (`StartOp`): the launch
   returns its result again, so the stash-kept message of 458 is shown as before.
8. Nits: `data-model.md` (`WasVisible` removed); clang-format churn in `salgitprogress.h`,
   `gcprogress.h`, `git451_tests.inc`, `gcframe.cpp` outside the change reverted (HEAD was not
   format-clean there).

After the fixes: build 0 errors; saltests 657,597 / 0 failed.

## GUI probe (`probe/probe461.ps1`, hidden desktop)

Probe fixes (the product was right each time): an unbalanced parenthesis; `$a` / `$A` are one
variable in PowerShell (`Pixels-Differ`); a second status note kept the first note's start;
appearance measured from OK in the Pull dialog instead of the run's start (lock on), 0.25-0.5 s
allowed (100 ms timer + the probe's sampling); `TcGit.Locked` follows the active tab - the
probe's own tab switch looked like "locked again"; R10 read the lock after the pull had ended;
R7 expected no window for staging that ran 0.4-0.7 s in the Debug build (the window is wanted
from 0.3 s, FR-002/FR-013); "closed <= 0.2 s after the last git exit" judged sampled git.exe
exits (a short process is missed, the refresh after the end adds later ones) - replaced by "the
window never showed an ended view" (FinishRun closes it in the same step), the sampled distance
reported.
