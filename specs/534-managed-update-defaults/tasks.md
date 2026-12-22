# Tasks: Update defaults of managed installations and no downgrade

## Phase 1: Foundational

- [ ] T001 Pure rules in `src/common/salupdinstall.h` and their checks in `src/saltests/saltests.cpp`

## Phase 2: User Story 1 - standard user, all-users installation (P1)

- [ ] T002 [US1] Facts, `UpdInstall_IsNotifyOnly`, Debug seam and start-up clean-up in `src/updinstall.cpp`, `src/updinstall.h`
- [ ] T003 [US1] Notification without downloads in `src/upddlg.cpp`; text in `src/texts.rh2`, `src/lang/texts.rc2`
- [ ] T004 [US1] About box links the release notes in `src/logo.cpp`
- [ ] T005 [US1] Probe `specs/534-managed-update-defaults/probe/notify534_probe.ps1`, before and after
- [ ] T006 [US1] Translations of the new text in `translations/`

## Phase 3: User Story 2 - multi-session host (P1)

- [ ] T007 [US2] Rows for a multi-session host in `specs/534-managed-update-defaults/probe/notify534_probe.ps1`

## Phase 4: User Story 3 - no downgrade (P1)

- [ ] T008 [P] [US3] `InitializeSetup` and `[CustomMessages]` in `setup/tandemcommander.iss`
- [ ] T009 [US3] Probe `specs/534-managed-update-defaults/probe/downgrade534_probe.ps1`, before and after

## Phase 5: User Story 4 - documentation (P2)

- [ ] T010 [P] [US4] `README.md`, `PRIVACY.md`, `help/src/hh/salamand/othertask_newversion.htm`, `configuration_gener.htm`
- [ ] T011 [P] [US4] `architecture/13-enterprise-readiness.md`; log lines in the policy and MSI items

## Phase 6: Polish

- [ ] T012 Encoding guard, `build.cmd full`, saltests, probe of feature 442, `fix-log.md`

T001 before T002; T002 before T003-T005; T008-T011 are independent.
