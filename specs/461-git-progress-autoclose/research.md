# Research: 461 Git Client operations — mandatory progress window, repository lock, auto-close

All decisions were taken autonomously from the code at `9f7586b8` (branch base) and the spec's
clarify session. The investigation that started the feature is in
`research/investigation-2026-12-10.md` (three agents, ~100 measured pulls).

## R1 — Where the window rules live

- **Decision**: replace `SalGitWindowWanted` / `SalGitStripWanted` in `src/common/salgitprogress.h`
  and add `SalGitSuccessKept`, `SalGitRunLocks`, `SalGitVeilWanted`, `SalGitDoneNoteWanted`; every
  timing constant there (`SALGIT_WINDOW_DELAY_MS` 1500 → 300, new `SALGIT_DONE_NOTE_MS` 4000).
  `saltests` cover them with the scenarios of the spec.
- **Rationale**: the 451 rules are already pure and tested there; the project rule "pure decisions
  in a header under `src/common/` with `saltests` checks".
- **Alternatives**: keeping the rules in `gcprogress.cpp` — untestable without a GUI probe.

## R2 — What decides "kept" after a success

- **Decision**: decided once, in `FinishRun`, from four facts: `Asked` (a question during the run),
  `HasMessage` (451's message rule, unchanged), the option `AutoCloseProgress` read at the end
  (clarify US3-3), and `RanLong` = the run lasted ≥ 0.3 s (the window would have been shown).
  `kept = Asked || HasMessage || (!AutoClose && RanLong)`. A success that is not kept is
  acknowledged at once (`AutoClosed`): window destroyed, lock released, status-bar note.
- **Rationale**: FR-005 forbids pointer, activation, scroll, expansion, duration-of-display as
  inputs. `RanLong` resolves the conflict FR-002 vs FR-013: with the option off, a 20 ms stage would
  otherwise pop a window that never showed progress; a message or a question still keeps the window
  (information would be lost otherwise). `RanLong` is measured on the run, not on visibility, so a
  run on an inactive tab is decided the same way (FR-015).
- **Removed inputs**: `Interacted`, `Hover`, `UserHidden`, `VisibleSince`, `OptionOn`
  (`ShowProgressWindow`), `FrameForeground` for the failure view.

## R3 — "Asked": how a question during the run is noticed

- **Decision**: three sources set `CGcOpRun::Asked`:
  1. the plug-in's sign-in question for the run (`GcSiShow`, the request's tab / clone run);
  2. any `CGcForm::Show` or `CGcFrame::Box` while a run's follow-up runs (`j.After`, the run is
     *held*): a thread-local `GcAskingRun` set by `GcRunJob` around `After`; a job started from
     `After` (merge after the merge/rebase question, force push) inherits `Asked`;
  3. a window of Git's own processes the run waits for (`WaitWindow`, D8 of 451: credential
     manager, editor, hook dialog).
- **Rationale**: these are exactly the places the Git Client stops for the person during a run;
  questions before the run (the Pull dialog, Undo's confirmation) are not part of the run.
- **Alternative**: counting `GcModalDepth` — also counts menus of other tabs: rejected.

## R4 — The lock: input filter in the message loop

- **Decision**: `CGcFrame::LockFilter(MSG*)` in the Git window thread's message loop, before the
  progress windows' keys and the accelerators. Input to a *locked target* is dropped:
  - keyboard `WM_KEYDOWN` / `WM_CHAR` / `WM_DEADCHAR` / `WM_KEYUP` of `VK_APPS` - after the
    window's accelerators had their chance (window-level commands such as Ctrl+Tab still work; a
    repository command reaches `OnCommand`, which refuses it under the lock with a beep);
    `WM_SYSKEY*` pass (Alt+menu, Alt+F4);
  - mouse button downs / double clicks, wheel, and moves (not while the target holds the capture:
    an ongoing drag ends normally); button ups always pass.
  - Locked targets: in the Git window every child except the tab strip, toolbar, status bar,
    progress strip, the veil, the "New Tab" page; the frame's own client area inside the veil
    rectangle (splitters); in a diff window of a locked repository its client area (the caption,
    sizing border, close box are non-client: move / minimise / close work; Esc closes it).
- **Rationale**: one place, effective from the first millisecond (FR-018: the lock starts at the
  operation's start, the veil only at 0.3 s), no focus moves (SC-004: no focus change, no
  selection flicker), works for posted test input too (probe).
- **Alternatives**: `EnableWindow(FALSE)` on every view — disabled custom lists repaint grey,
  the focus is lost; moving the focus to the veil — a focus change for every quick stage.

## R5 — The veil: a layered child window

- **Decision**: `CGcVeil` (`gcveil.cpp/.h`), a child window with `WS_EX_LAYERED` and
  `SetLayeredWindowAttributes(LWA_ALPHA)`, filled with the theme's colour: Light white α 150,
  Dark `BgContent` α 150, High Contrast `COLOR_WINDOW` α 170; it eats mouse input, shows the
  arrow, `MA_ACTIVATEANDEAT`. The Git window's veil covers `{0, below the toolbar, width, above the
  progress strip}` (banner, sidebar, views; the tab strip, toolbar, strip and status bar stay
  clear); each diff window has its own over its whole client area. Kept at the top of the
  siblings' z-order (re-asserted after each layout).
- **Rationale**: child layered windows are supported from Windows 8 when the executable's manifest
  declares it (`src/manifest.xml` declares Windows 10/11); DWM composes it over its siblings, so
  the views paint normally beneath. No process-wide visual change (constitution VI).
- **Alternative**: an owned layered popup tracking the frame — must follow moves, sizes,
  minimise, z-order with other applications; rejected.

## R6 — Operation started during a background fetch (FR-024)

- **Decision**: `BeginOp` no longer refuses a tab whose background fetch runs: it cancels the
  background fetch (`BgCancel`, renewed for later ones), marks the run `WaitingBg` (phase "Waiting
  for the background download to finish..."), and the job's start is deferred
  (`CGcTabRepo::DeferredStart`) until the background fetch's completion handler runs it. A cancel
  while waiting ends the run as cancelled with "Nothing was changed" (the worker sees the cancel
  before its first step - existing code).
- **Rationale**: two Git processes in one repository can collide on its locks; the background
  fetch is read-only and quiet and runs again later.

## R7 — The success note (FR-025)

- **Decision**: shown in the **status bar's operation field** (right end): "✓ Pull finished." for
  4 s, then "Ready" again.
- **Rationale**: the progress strip changes the views' height when it appears (32 DIP); a note
  after every stage or commit would make the lists jump twice. The status bar is the same bar at
  the bottom of the Git window the maintainer chose ("Lišta dole v Git okně"); the spec's FR-025
  wording follows.

## R8 — The window must not cover a question (FR-011)

- **Decision**: a run's window that is not on screen is not created / shown while a modal box,
  dialog or menu of the Git window's thread is open (`GcModalDepth > 0`); it appears when it
  closes. The sign-in question is owned by the Git window (not the progress window).
- **Rationale**: the sign-in dialog disables the thread's visible windows when it opens; a window
  that appears later was enabled and on top of it (finding of the investigation).

## R9 — Failure view

- **Decision**: a failure always shows its error view while its tab is active (no
  `FrameForeground || WasVisible` condition); shown without activation, placed under other
  applications' windows when the Git window is not in front (451 S10, unchanged).
- **Rationale**: the window and the veil go together (FR-019 / FR-020): a locked repository without
  its window would leave the user nothing to close.

## R10 — Strings and translations

New: `IDS_PW_WAITBG`, `IDS_PW_KEPT_OPTION`, `IDS_PW_KEPT_ASKED`, `IDS_PW_TABWAITS`,
`IDS_G_O_AUTOCLOSE`, `IDS_G_O_AUTOCLOSE_HINT` (new ids in existing bundles). Removed:
`IDS_G_O_PROGRESSWND`, `IDS_G_O_PROGRESSWND_HINT`, `IDS_PW_BTN_BG`, `IDS_PW_BG_TIP`,
`IDS_PW_SHOWMSG`. Two-stage `.slt` refresh (`build_langs.cmd --export-templates --module
gitclient`, `translate.merge`), pins for removed ids dropped.
