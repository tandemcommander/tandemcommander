# Tasks: Git Client — a progress window for long-running Git operations (451)

**Input**: `spec.md` (Q1–Q3 of specify, 4 clarify answers), `plan.md`, `research.md`,
`research/pull-two-step.md`, `data-model.md`, `contracts/progress-window.md`,
`contracts/git-steps.md`, `quickstart.md`.

**Tests**: every pure rule gets `saltests` checks (`src/saltests/git451_tests.inc`); the window
is checked by the hidden-desktop probe `probe/probe451.ps1` in both themes; the 449 probes I1–I4
run again as the regression; independent refute-first code reviews and UX/UI reviews with the
probe's screenshots (FR-031).

**State**: written after the implementation as the record of the work done (the run was
autonomous; tasks.md had not been generated before implement). `[X]` = done and verified, with
the evidence named.

## Format: `[ID] [P?] [Story] Description`

---

## Phase 1: Measure

- [X] T001 Record the 449 behaviour in `fix-log.md` *Before* (band only, no phases / counts / steps,
  Esc cancels, one `git pull`).
- [X] T002 Fixture and slow transport: `probe/slow_transport.py` (`ext::` helper, delay and rate from
  `slow.ctl`), bare remote with ~1,500 objects, a second clone pushing like a colleague.
- [X] T003 Negative control: the probe's rows against the 449 build (see `fix-log.md` *Negative
  control*).

## Phase 2: Pure rules (`src/common/salgitprogress.h`)

- [X] T010 [P] [US1] Progress classification of Git's stderr pieces (phase, percent, counts,
  amount, rate, server side) — `TestGitProgress451`.
- [X] T011 [P] [US4] Output buffer: `\r` replaces the line, 500 lines, redaction, `HasMessage`
  (CRLF warnings are not messages) — `TestGitMessages451`.
- [X] T012 [P] [US1] Elapsed format, timing decisions (`CSalGitProgressTiming`) — saltests.
- [X] T013 [P] [US1] `SalGitUrlHost` (no user / password; `ext::` / `<helper>::` addresses) — saltests.
- [X] T014 [US2] Pull plan: `SalGitPullConfigFromList`, `SalGitPullPlan`, `SalGitPullStepA`,
  `SalGitPullStepB`, `SalGitPullReflogAction` per research/pull-two-step.md — `TestGitPullPlan451`.
- [X] T015 [P] `salsvgpixels.h` (nanosvg's premultiplied BGRA to the DIB) — `TestSvgPixels451`.

## Phase 3: Process and steps

- [X] T020 [US1] `CGcRun::OnLine` for every output piece; `CGcRunWatch` (job handle) — `gcprocess.*`.
- [X] T021 [US2] Step classes, titles, `Restores`, `NoCancelId`; `CGcOpRun::Attach` never cancels a
  write step — `gcops.*`, `gcprogress.*`.
- [X] T022 [US2] `GcRunJob`: cancel between steps, restore after cancel / network failure, stop
  after a write failure; outcome texts (no change, partial, restored, push may have landed).
- [X] T023 [US2] `RunOp` / `RunOpSeq` removed (no callers); every operation is a job.
- [X] T024 [US2] Esc never cancels (FR-020); `CM_B_CANCEL` checks *Cancel available*.
- [X] T025 [US2] `CGcJobStep::Prepare` (the worker decides step B of the pull after its fetch).

## Phase 4: The run model and the window

- [X] T030 [US1] `CGcProgressWnd`: heading, sub-line, phase, bar, detail, elapsed, note, steps,
  output, buttons; layout by DIP, both themes; `WM_GETMINMAXINFO` follows `Layout` (`WantH`).
- [X] T031 [US1] Timer (100 ms, coalesced), the strip of runs, the taskbar (`ITaskbarList3`, FR-032).
- [X] T032 [US5] Per tab: hidden on a tab switch, a failure on an inactive tab marks the tab;
  Run in Background / reopen (View menu, strip); F6.
- [X] T033 [US4] Success closes after 1.5 s unless a message; failure / message opens the output at
  the first message without taking the focus.
- [X] T034 [US1] Clone as a run (phases, counts, percent; cancel removes the folder).
- [X] T035 [P] Screen readers: UIA notifications; accessible names of steps and values.

## Phase 5: Two-step pull and progress switches

- [X] T040 [US2] `GcRunPull`: plan inputs (config list, upstream, operation in progress, tracked
  changes), step A with the fork point, step B decided after the fetch, `GIT_REFLOG_ACTION`,
  one pull with the setting named.
- [X] T041 [US1] `--progress` where accepted (contracts/git-steps.md §5); `GIT_LFS_FORCE_PROGRESS`.
- [X] T042 `SalGitPullModeFromConfig`: `pull.ff=only` wins over `pull.rebase` (F3).

## Phase 6: Option, icon, strings

- [X] T050 [P] `ShowProgressWindow` option (Options > General) and its hint.
- [X] T051 [P] `Success` icon (light / dark) via `gen_fluent_git.py` (BOM kept); icon colours fixed
  (F2).
- [X] T052 Strings in `gitclient.rh2` / `lang.rc2`; N6 access key (`Re&cent`).
- [X] T053 Two-stage `.slt` refresh, read-back, pins; `build.cmd full`.

## Phase 7: Probes and reviews

- [X] T060 `probe451.ps1` light and dark: 0 FAIL (incl. PULL-MERGE-EXACT, PULL-REBASE-EXACT).
- [X] T061 449 probes I1–I4: 0 FAIL.
- [X] T062 Restored-tab fix (F1) and the probe guards (the incident in `fix-log.md`).
- [ ] T063 Independent refute-first reviews (engine and cancel, pull exactness) and UX/UI review of
  the screenshots; fixes of their findings; another round until no MUST remains.

## Phase 8: Close

- [ ] T070 `FEATURE-HISTORY.md` entry and index row; `CHANGELOG.md` *unreleased*.
- [ ] T071 `closing-report.md`; person checks (FOREGROUND, NARRATOR, DPI-HC, SIGN-IN) as lines of
  the *Manual checks owed before the next release* item; Inbox items for findings of severity >= 6.
- [ ] T072 Checks: `check_encoding.py --strict`, `check_iconset.py`, `check_portable_regsites.py`,
  `saltests`, PRIVACY.md review (new stored option).
