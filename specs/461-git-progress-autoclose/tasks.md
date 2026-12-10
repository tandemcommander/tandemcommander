# Tasks: Git Client operations — mandatory progress window, repository lock, auto-close

**Input**: `specs/461-git-progress-autoclose/` (spec.md, plan.md, research.md R1–R10, data-model.md,
contracts/progress-window-461.md, quickstart.md)
**Tests**: requested by the maintainer ("vše detailně otestuj, cílem je stabilita"): saltests for
every pure rule, a GUI probe on the hidden desktop, an independent refute-first review.

## Format: `[ID] [P?] [Story] Description`

## Phase 1: Setup

- [X] T001 Start `specs/461-git-progress-autoclose/fix-log.md` (baseline: build of `9f7586b8`, saltests count, measurements of `research/`)
- [X] T002 Build the base (`build.cmd`) and record the saltests count and the 451 probe's state as the negative-control reference in `specs/461-git-progress-autoclose/fix-log.md`

## Phase 2: Foundational (blocking)

- [X] T003 Rewrite the pure rules in `src/common/salgitprogress.h`: `SALGIT_WINDOW_DELAY_MS` 300, `SALGIT_DONE_NOTE_MS` 4000; `CSalGitWindowInputs` without `Interacted`, `Hover`, `UserHidden`, `VisibleSince`, `OptionOn`, `WasVisible`, `FrameForeground`, with `Kept`; new `SalGitWindowWanted`, `SalGitStripWanted`; new `SalGitSuccessKept`, `SalGitRunLocks`, `SalGitVeilWanted`, `SalGitDoneNoteWanted` (contract C1, C3, C4)
- [X] T004 Rewrite the 451 window/strip checks and add the 461 checks in `src/saltests/git451_tests.inc` (or a new `git461_tests.inc` included next to it): every row of contract C3, lock and veil timing, the note's 4 s, FR-002 vs FR-013 (`RanLong`)
- [X] T005 Add `Asked`, `Kept`, `AutoClosed`, `WaitingBg` and remove `Interacted`, `Hover`, `UserHidden`, `VisibleSince` from `CGcOpRun` in `src/plugins/gitclient/gcprogress.h`; declare `GcNoteQuestion()` and the thread-local asking run
- [X] T006 Replace `ShowProgressWindow` by `AutoCloseProgress` (default TRUE, missing = TRUE) in `src/plugins/gitclient/gcconfig.h` and `src/plugins/gitclient/gcconfig.cpp`

## Phase 3: User Story 2 — a clean success closes at once (P1) 🎯 MVP

**Goal**: the end of a run is decided only by its outcome, questions, messages and the option.
**Independent test**: probe rows CLEAN-CLOSE (with posted click / move / expanded output), MESSAGE-KEEPS, CANCEL-KEEPS, FAIL-KEEPS.

- [X] T007 [US2] `FinishRun` in `src/plugins/gitclient/gcprogress.cpp`: compute `Kept` (`SalGitSuccessKept` with the option at the end, `Asked`, `HasMessage`, `RanLong`); a success not kept → `Acknowledged`, `AutoClosed`, window destroyed; an inactive tab's kept result stays unacknowledged
- [X] T008 [US2] `TickRuns` in `src/plugins/gitclient/gcprogress.cpp`: new inputs (`GcPwInputs`), no hover / `GetCursorPos`, the end view destroyed as soon as it is not wanted, the timer's `need` / `fast` from running runs, kept results and the note; `WaitWindow` searched while running (any visibility) and sets `Asked`
- [X] T009 [US2] Remove every `Interacted` assignment, the hover code and `UserHidden` in `src/plugins/gitclient/gcprogress.cpp` (`Activate`, `OnCommand`, `WM_ACTIVATE`, `EN_VSCROLL` / `EN_SETFOCUS`, `WM_ENTERSIZEMOVE`, `GcProgressShowRun`)
- [X] T010 [US2] Mark `Asked`: `GcNoteQuestion()` in `CGcForm::Show` (`src/plugins/gitclient/gcform.cpp`) and `CGcFrame::Box` (`src/plugins/gitclient/gcframe.cpp`); `GcRunJob` sets the asking run around `j.After` and a job begun while the tab's run is held inherits `Asked` (`src/plugins/gitclient/gcops.cpp`, `BeginOp` in `gcframe.cpp`)
- [X] T011 [US2] Sign-in question: owner = the Git window, marks its run `Asked` (`src/plugins/gitclient/gcsignin.cpp`)
- [X] T012 [US2] The kept-reason notes in `GcPwNote` (`IDS_PW_KEPT_OPTION`, `IDS_PW_KEPT_ASKED`; message notes unchanged) in `src/plugins/gitclient/gcprogress.cpp`
- [X] T013 [US2] Status-bar success note for 4 s (`SalGitDoneNoteWanted`, success icon, `IDS_PW_DONE`) and probe seam `TcGit.DoneNote` in `UpdateStatusBar` (`src/plugins/gitclient/gcframe.cpp`); `UpdateProgressStrip` without the success band and *Show Message*; `CM_B_SHOWMSG` retired in `src/plugins/gitclient/gccommands.cpp`

## Phase 4: User Story 1 — every operation shows its progress (P1)

**Goal**: window at 0.3 s, mandatory while running, never over a question.
**Independent test**: probe rows SHOW-AT-300, QUICK-NOTHING, NO-BG-BUTTON, ESC-NOTHING.

- [X] T014 [US1] `CGcProgressWnd` in `src/plugins/gitclient/gcprogress.cpp`: *Run in Background* removed (not created, not placed, tooltip gone); running: Esc / close box / `IDOK` do nothing except `IDOK` = Cancel when it can cancel, default button Cancel or none; ended as 451
- [X] T015 [US1] Do not create / show a run window that is not on screen while `GcModalDepth > 0` (`TickRuns`, `src/plugins/gitclient/gcprogress.cpp`); a failure always wanted on its active tab (R9)
- [X] T016 [US1] Strings: add `IDS_PW_WAITBG`, `IDS_PW_KEPT_OPTION`, `IDS_PW_KEPT_ASKED`, `IDS_PW_TABWAITS`, `IDS_G_O_AUTOCLOSE`, `IDS_G_O_AUTOCLOSE_HINT`; remove `IDS_G_O_PROGRESSWND`, `IDS_G_O_PROGRESSWND_HINT`, `IDS_PW_BTN_BG`, `IDS_PW_BG_TIP`, `IDS_PW_SHOWMSG` in `src/plugins/gitclient/gitclient.rh2` and `src/plugins/gitclient/lang/lang.rc2` (new ids in existing bundles)

## Phase 5: User Story 5 — the repository is locked (P1)

**Goal**: no input reaches the locked repository; a veil from 0.3 s; diff windows too.
**Independent test**: probe rows LOCK-INPUT (posted clicks, keys, wheel to history, sidebar, lists, commit field), LOCK-TABSWITCH, VEIL-300, VEIL-END, DIFF-VEIL.

- [X] T017 [P] [US5] New `src/plugins/gitclient/gcveil.h` / `gcveil.cpp`: `CGcVeil` (layered child, theme colour and alpha, eats mouse, arrow cursor, `MA_ACTIVATEANDEAT`, `Show(rect)`, `Hide`, `OnThemeChanged`); add to `src/plugins/gitclient/vcxproj/gitclient.vcxproj` and `.filters`
- [X] T018 [US5] `CGcFrame::RepoLocked`, `LockFilter(MSG*)` and the loop call in `src/plugins/gitclient/gcframe.cpp` / `gcframe.h` (research R4); `FocusNextPane` → tab strip while locked
- [X] T019 [US5] The Git window's veil: rectangle in `Layout`, shown / hidden by `TickRuns` (`SalGitVeilWanted`), z-order top, theme change, probe seams `TcGit.Locked`, `TcGit.Veil` (`gcframe.cpp`, `gcprogress.cpp`)
- [X] T020 [US5] `CmdEnabled` under the lock (`src/plugins/gitclient/gcchrome.cpp`) and the gate at the top of `OnCommand` (`src/plugins/gitclient/gccommands.cpp`); toolbar / menu refreshed when the lock ends (`FinishRun`, `AckRun`)
- [X] T021 [US5] Diff windows: veil over the client area and input dropped while their tab's repository is locked; `GcDiffWindowsLock(tabId, locked, veil)`, `GcDiffWindowLocked(HWND)` (`src/plugins/gitclient/gcdiffwnd.cpp` / `.h`)

## Phase 6: User Story 3 — the option (P2)

- [X] T022 [US3] Options dialog: the check box `IDS_G_O_AUTOCLOSE` and hint replace the 451 option (`src/plugins/gitclient/gcdialogs.cpp`)

## Phase 7: User Story 4 and edge cases

- [X] T023 [US4] Tab mark "a result waits" (`CGcTabItem::Waits`, Info icon, `IDS_PW_TABWAITS`) in `src/plugins/gitclient/gcwidgets.h` / `gcwidgets.cpp` and `UpdateTabs` (`gcframe.cpp`)
- [X] T024 [US4] FR-024: `BeginOp` accepts a tab whose background fetch runs (cancels it, renews `BgCancel`), `WaitingBg` phase `IDS_PW_WAITBG`, deferred start `CGcTabRepo::DeferredStart` run by the background fetch's completion (`gcframe.cpp`, `gcframe.h`, `gcops.cpp` incl. Undo)

## Phase 8: Polish, tests, documentation

- [X] T025 Build Debug x64; saltests 0 failed; `tools/check_encoding.py` TOTAL 0; clang-format the changed files
- [X] T026 GUI probe `specs/461-git-progress-autoclose/probe/probe461.ps1` (hidden desktop, registry backup / restore, neutralised tabs, slow transport): all rows of quickstart §2, several runs each; negative control on the base build
- [X] T027 Regression: the 451 probe rows that still apply; 449 I1–I4
- [X] T028 Independent refute-first review (agent) of the diff; fix its MUST findings; re-run probe and saltests
- [X] T029 Translations: `build_langs.cmd --export-templates --module gitclient`, `translate.merge` (DeepL), read back 8 languages, pins for removed ids dropped, `translate.slt --verify`; `build.cmd full`
- [X] T030 [P] Help page `help/src/hh/salamand/plugins_gitclient.htm`: the progress window, the lock, the option
- [X] T031 [P] `CHANGELOG.md` (Unreleased), `specs/FEATURE-HISTORY.md` entry 461, the 451 line of the manual-checks backlog item, `closing-report.md`
- [X] T032 Commit on the feature branch

## Dependencies

- T003 → T004 → (T005, T006) → US2 (T007–T013) → US1 (T014–T016) → US5 (T017–T021) → US3 (T022) → US4 (T023, T024) → Polish.
- T017 can be written in parallel with T007–T016 (new files).
- T030, T031 in parallel after T028.

## Implementation strategy

MVP = Phases 2–3 (deterministic auto-close); then the mandatory window (US1), the lock (US5), the
option (US3), the marks and background hand-off (US4); tests at the end of each phase with
saltests, the full probe after Phase 7.
