# Tasks: Security policy and private vulnerability reporting

**Input**: `specs/533-security-policy/` (spec.md, plan.md, research.md, quickstart.md)

## Phase 1: Setup

- [X] T001 Record the state before the change in specs/533-security-policy/fix-log.md

## Phase 2: Foundational

None.

## Phase 3: User Story 1 - report privately (P1)

**Independent test**: follow the reporting steps from the front page.

- [X] T002 [US1] Write the reporting, "what happens next" and advisory sections of SECURITY.md (FR-002, FR-003, FR-004, FR-005)
- [X] T003 [US1] Link the policy from README.md: a *Security* section and the root file list (FR-006)

## Phase 4: User Story 2 - the support policy (P1)

**Independent test**: 0.5.0's last day follows from the policy.

- [X] T004 [US2] Write the supported versions in SECURITY.md exactly as decided, with one dated example (FR-001)
- [X] T005 [P] [US2] Mark what is done in architecture/13-enterprise-readiness.md §8 and §9 item 2

## Phase 5: User Story 3 - a fix of the previous MINOR (P3)

**Independent test**: the procedure agrees with release.py, the update check and the winget workflow.

- [X] T006 [US3] Add *Security fixes and advisories* to backlog/RELEASE.md (FR-007)

## Phase 6: Polish

- [X] T007 Run the checks of specs/533-security-policy/quickstart.md and record them in fix-log.md
- [X] T008 Add the maintainer's steps to the release checklist item in backlog/items/manual-checks-owed-before-the-next-release/desc.md (FR-008)

## Dependencies

T001 first; T002 before T003 and T004 (same file); T005 and T006 independent; T007 last but T008. MVP: T001 to T004.
