# Tasks: The installer installs the licence texts the notices promise

**Input**: `specs/441-installer-licence-texts/` (spec, plan, research, data-model, contracts, quickstart)
**Tests**: the probe `probe/installer_licence_probe.ps1` (the feature is verified by an installation;
the spec's SC-001 - SC-004 name it).

## Phase 1: Setup

- [X] T001 Record the measurement and the before run of the probe in specs/441-installer-licence-texts/fix-log.md (result_before.txt: L1, L2 FAIL)

## Phase 2: Foundational

- [X] T002 Move the portable packer's licence entries into `licence_files()` (returning `[(relative name, source path)]`, the same entries in the same order) and use it in `main()` in tools/portable/make_portable_zip.py

## Phase 3: User Story 1 - the licence texts are in the installation folder (P1)

**Goal**: an installation holds the 9 licence files of the set, the same as the portable ZIP.
**Independent test**: probe rows L1, L2, L3, L4 PASS.

- [X] T003 [US1] Add the five `[Files]` entries (LICENSE as LICENSE.txt; doc\third_party.txt; doc\license\*.txt; the two 7-Zip texts renamed) with `Flags: ignoreversion` and a feature-441 comment in setup/tandemcommander.iss; check FR-006: `git diff` of the script shows only these lines and the comment
- [X] T004 [US1] Run the probe after the change (specs/441-installer-licence-texts/probe/result_after.txt) and the negative control with the script of 9ea05478 (probe/result_negative.txt)
- [X] T005 [US1] Check FR-008: a probe copy with a missing source fails to compile (record in specs/441-installer-licence-texts/fix-log.md)
- [X] T006 [US1] Check the portable ZIP is unchanged by T002: pack the portable tree and run specs/428-portable-build/probe/zip_check.py, compare the licence entries with the ZIP before (fix-log)

## Phase 4: User Story 2 - uninstalling removes them (P2)

**Goal**: the uninstaller removes the licence files and the doc folder.
**Independent test**: probe rows U1, U2 PASS (part of T004's run).

- [X] T007 [US2] Confirm U1 / U2 in result_after.txt and record them in specs/441-installer-licence-texts/fix-log.md

## Phase 5: Polish

- [X] T008 Update PRIVACY.md *Installing and uninstalling* (the installer copies the licence texts; uninstalling removes them)
- [X] T009 [P] Update the 428 package-layout contract reference if it names the installer as lacking the texts (specs/428-portable-build/contracts/package-layout.md - read only; no change if it does not)
- [X] T011 CHANGELOG.md entry: the tree has no `## [Unreleased]` section (0.4.0 tagged), so the entry goes into closing-report.md for the maintainer (SKILL step 8.5)
- [X] T010 Encoding guard `python tools/check_encoding.py --strict`, `build.cmd` (Debug), the portable tools' unit tests `python tools/portable/test_dist_summary.py` (fix-log)

## Dependencies

T001 -> T002 -> T003 -> T004 -> (T005, T006, T007) -> T008 -> T011 -> T010. T009 independent.
US2 depends on US1's install (the same probe run).

## Implementation strategy

One small change; MVP = US1 + US2 together (one probe run proves both).
