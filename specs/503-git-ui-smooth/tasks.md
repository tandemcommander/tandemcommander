# Tasks: Smooth Git Client operation feedback (503)

**Input**: `specs/503-git-ui-smooth/` (spec, plan, research, data-model, contracts, quickstart)
**Tests**: requested - saltests for the pure rules, probe503 on the hidden desktop (maintainer decision: repeated, independent).

## Phase 1: Setup

- [X] T001 Start `specs/503-git-ui-smooth/fix-log.md` with the HEAD measurement (probe/result_head_before.txt)

## Phase 2: Foundational (measurement seams, then the "before")

- [X] T002 Add the seams `TcGit.Seam503`, `TcGit.TbLocked`, `TcGit.Stale` in src/plugins/gitclient/gcveil.cpp (UpdateLock) and the progress window's paint counters `TcGit.PwPaint` / `TcGit.PwScreen` (a counting subclass on every child, the dialog's WM_PAINT) in src/plugins/gitclient/gcprogress.cpp - no behaviour change
- [X] T003 Build, run probe503 three times on the seam build (the "before" with counters) into specs/503-git-ui-smooth/probe/result_before_seam_N.txt; commit the seam as its own commit
- [X] T004 Pure rules in src/common/salgitprogress.h: `SALGIT_MIN_SHOWN_MS`, `SALGIT_PHASE_DWELL_MS`, `SALGIT_NUMBER_PACE_MS`, fade constants, `CSalGitPaced<T>`, `SalGitPhaseBand` / `SalGitOverallPercent`, `CSalGitBarPace`, `CSalGitShowHold`, `SalGitFadeAlpha`; `SALGIT_STRIP_DELAY_MS` = 300
- [X] T005 saltests `TestGitSmooth503` in src/saltests/saltests.cpp (pace, band, monotonic bar, hold, fade) - with a negative control

## Phase 3: User Story 1 - calm progress window (P1)

- [X] T006 [US1] Buffered static / bar subclasses and the dialog's buffered background in src/plugins/gitclient/gcprogress.cpp; the bar's range set once, its position only on change
- [X] T007 [US1] Run pace (`GcRunShown`) for the phase, percent, detail and bar; window, strip and taskbar use it (src/plugins/gitclient/gcprogress.cpp, gcprogress.h)
- [X] T008 [US1] Layout: reserve the note line while running with a write step; invalidate only moved controls (src/plugins/gitclient/gcprogress.cpp)

## Phase 4: User Story 2 - no flash for a quick operation (P1)

- [X] T009 [US2] Window linger after a clean success shown < 1 s (`CGcFrame::PwLinger`, AckRun, TickRuns) in src/plugins/gitclient/gcprogress.cpp, gcframe.h
- [X] T010 [US2] Veil fade + hold + input pass-through when unlocked; toolbar / commit bar look follows the veil (src/plugins/gitclient/gcveil.cpp, gcveil.h, gcchrome.cpp, gcframe.h, gcwidgets.cpp)
- [X] T011 [US2] Strip: hold, appears at 0.3 s, lies over the views of the locked active tab (src/plugins/gitclient/gcprogress.cpp UpdateProgressStrip, gcframe.cpp Layout)

## Phase 5: User Story 3 - no stale banner with AutoRefresh (P2)

- [X] T012 [US3] `UpdateBanner` skips `IDS_B_STALE` with AutoRefresh on; `RefreshStaleOnActivate` from the frame's and the progress window's WM_ACTIVATE (src/plugins/gitclient/gcframe.cpp, gcprogress.cpp)

## Phase 6: Polish & verification

- [X] T013 Encoding guard, build, saltests; probe503 three runs after the fix (result_after_N.txt); regression probes 461 and 457 flicker
- [X] T014 Person check line in the release checklist item (screen recording in Light / Dark / HC)
- [X] T015 fix-log.md complete (before / after, commands, numbers)

## Dependencies

T002 → T003 (before) → T004/T005 → US1, US2, US3 (US2 T011 uses T007's shown values) → T013-T015.

## Implementation strategy

Seam first and measured (the maintainer's decision), then the pure rules with tests, then the three stories, then three probe runs and the independent review.
