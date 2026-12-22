# Tasks: The server checks every change, and releases can be verified

- [ ] T001 [US1] Rewrite `.github/workflows/pr-msbuild.yml`: triggers, concurrency, Debug + `saltests`, `full release`, logs (FR-001 - FR-004)
- [ ] T002 [US2] Pin every action, no kept credentials, in all workflows (FR-005)
- [ ] T003 [US2] `tools/check_workflow_pins.py` with tests, called by `build.cmd` (FR-006)
- [ ] T004 [US2] `.github/dependabot.yml` (FR-007)
- [ ] T005 [US3] `release.py body` with tests; release procedure and skill reference (FR-008)
- [ ] T006 [US4] Dated renewal and stolen-key steps in `backlog/RELEASE.md`; links from `README.md` and `architecture/12` (FR-009)
- [ ] T007 [US4] Correct the date comment in `src/common/salupdinstall.h` (FR-010)
- [ ] T008 [US4] Publisher values in `architecture/13-enterprise-readiness.md` (FR-011)
- [ ] T009 Remove `True` and `probe.obj`; `.gitignore` (FR-012)
- [ ] T010 `README.md` and `architecture/03` describe the check
- [ ] T011 Verify: fresh clone with the workflow's commands, negative controls (SC-001 - SC-005)
- [ ] T012 Lines of the release checklist (FR-013)
