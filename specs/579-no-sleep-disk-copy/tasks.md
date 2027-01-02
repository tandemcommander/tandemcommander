# Tasks: Copying on disks - no automatic sleep of the computer while an operation works

**Input**: [spec.md](spec.md), [plan.md](plan.md), [research.md](research.md)

## Phase 1: User Story 1 - a long copy finishes (P1)

**Goal**: FR-001 to FR-003, FR-005 to FR-007. **Independent test**: the rows `copy`, `move`, `delete`, `attrs`, `cancel`, `outside`, `wake` of the probe.

- [X] T001 [US1] The rule and the request (FR-002, FR-005, FR-006) in `src/common/salkeepawake.h`, its checks in `src/saltests/awake579_tests.inc`
- [X] T002 [US1] The dialog asks from the start of the worker to its end, *Cancel* and a worker that is left included (FR-001, FR-003, FR-007) in `src/dialogs.cpp`, `src/dialogs.h`

## Phase 2: User Story 2 - what only waits keeps nothing awake (P2)

**Goal**: FR-004, FR-005. **Independent test**: the rows `question`, `error`, `pause`, `menu`, `cancelno`, `queue`, `two`.

- [X] T003 [US2] Questions; pause, its menu, resume and the queue (FR-004) in `src/dialogs.cpp`

## Phase 3: Checks

- [X] T004 [US1] [US2] The probe `specs/579-no-sleep-disk-copy/probe/awake579_probe.ps1`, run on the program before and after (SC-001, SC-002)
- [X] T005 Builds (also `translator.vcxproj` from scratch: `src/common` and `src/vcxproj` change), encoding guard, `saltests` (SC-003)
- [X] T006 Both consultants about the finished diff; the independent review
- [X] T007 `CHANGELOG.md` (FR-008), `specs/FEATURE-HISTORY.md`, the release checklist, closing report, backlog; the run's own folder removed

## Dependencies

T001 before T002 before T003; T004 to T006 after them, T007 last.
