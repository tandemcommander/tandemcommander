# Tasks: A straightforward installer without the licence and AI-disclaimer pages, with a simple unattended install

**Input**: Design documents from `specs/447-installer-silent-simple/`
**Prerequisites**: plan.md, spec.md, research.md, data-model.md, contracts/installer-command-line.md, quickstart.md

**Tests**: the spec's independent tests are run by a probe (`probe/installer_probe.ps1`) on the
hidden desktop with a probe installer generated from the real script (research R7); steps that need
elevation are recorded as owed to a person.

## Format: `[ID] [P?] [Story] Description`

## Phase 1: Setup

- [X] T001 Start the running log `specs/447-installer-silent-simple/fix-log.md` (baseline: tree `e51a781e`, 0.4.0 installed per machine on the probe machine, session not elevated, Inno Setup 7)
- [X] T002 Record the baseline wizard of 0.4.0 from the script (pages: License, Disclaimer, Select Destination, Select Tasks, Ready, Installing, Finished) in `specs/447-installer-silent-simple/fix-log.md`

## Phase 2: Foundational

- [X] T003 Write the probe `specs/447-installer-silent-simple/probe/installer_probe.ps1`: generate `TC447 Probe` from `setup/tandemcommander.iss` (replace `AppId`, `MyAppName`, `MyAppExeName`, `[Files]` with one payload file, drop `[Icons]` and `[Run]`, absolute `SetupIconFile`; keep `[Setup]`/`[Languages]`/`[Code]` verbatim and assert it), compile with ISCC into `%TEMP%`, refuse to run when a probe installation exists, and write `probe/result.txt` rows (`PASS` / `FAIL` / `NOT DRIVEN`)
- [X] T004 Run the probe against the UNCHANGED script as the negative control and record in `fix-log.md` that it shows License Agreement, Disclaimer (Next disabled) and Ready to Install (`probe/result_before.txt`)

## Phase 3: User Story 1 - Install without reading and accepting legal pages (P1) - MVP

**Goal**: no licence, disclaimer or Ready page; last pre-installation page says *Install*.
**Independent Test**: probe cases I1 (fresh, English) and I2 (update, Czech) walk the wizard page by page.

- [X] T005 [US1] In `setup/tandemcommander.iss` remove `LicenseFile=license.txt` and add `DisableReadyPage=yes` with a comment (licence texts are installed, 441; Inno does not relabel Next)
- [X] T006 [US1] In `setup/tandemcommander.iss` remove the `[CustomMessages]` section (disclaimer strings only)
- [X] T007 [US1] In `setup/tandemcommander.iss` `[Code]` remove the disclaimer variables, `DisclaimerCheckClick`, `InitializeWizard`; rewrite `CurPageChanged` to set `msgButtonInstall` on `wpSelectTasks`/`wpReady`, `msgButtonFinish` on `wpFinished`, `msgButtonNext` otherwise; keep a warning comment that a page disabling Next needs a `WizardSilent` guard (072); keep 080/087 code
- [X] T008 [P] [US1] Delete `setup/license.txt` (byte-identical to `LICENSE`, no other user)
- [X] T009 [US1] Run `python tools/check_licence_files.py` and compile the real script with `ISCC /O%TEMP%\tc447` (never into `setup/output`); record in `fix-log.md`

## Phase 4: User Story 2 - Fully unattended installation (P1)

**Goal**: the documented command lines install/update with no window and exit code 0.
**Independent Test**: probe cases S0 (negative control without `/SUPPRESSMSGBOXES`), S1 (fresh `/CURRENTUSER`), S2 (update without switch), U (silent uninstall), R (real installer per user into a scratch folder with the licence texts).

- [X] T010 [US2] Add the silent cases S0, S1, S2, U and the real-installer case R to `specs/447-installer-silent-simple/probe/installer_probe.ps1` (window watch on the setup processes, exit codes, HKCU/HKLM uninstall keys, install folder, log lines)
- [X] T011 [US2] Document the unattended installation in `README.md` (*Installing*: the per-user and per-machine command lines, `/SUPPRESSMSGBOXES` required, update without a switch, opposite switch = second copy, exit codes) per `contracts/installer-command-line.md`

## Phase 5: User Story 3 - Default mode stays per machine and is documented (P2)

**Goal**: no change of the mode logic; the documentation states it.
**Independent Test**: probe confirms S2 keeps per-user mode without elevation; elevated cases are NOT DRIVEN rows for a person.

- [X] T012 [US3] Confirm `PrivilegesRequired` (default), `PrivilegesRequiredOverridesAllowed=dialog` and `UsePreviousPrivileges` (default) are untouched in `setup/tandemcommander.iss`; add the NOT DRIVEN rows (elevated install, opposite switch over a per-machine install, UAC from a normal session) to `probe/installer_probe.ps1`

## Phase 6: User Story 4 - winget keeps working (P2)

**Goal**: manifests unchanged and valid; README accurate.
**Independent Test**: `tools/winget/publish.ps1 -LocalFile <probe-compiled real installer> -SkipSignatureCheck` dry run generates and validates; elevated pre-submission check is a person's step.

- [X] T013 [P] [US4] Update `tools/winget/README.md`: the silent-install test no longer mentions a disclaimer page, the 0.1.6 history says the page was removed in 447, the pre-submission check keeps `/SUPPRESSMSGBOXES`
- [X] T014 [US4] Run the `publish.ps1` dry run against the compiled real installer if `winget` is available; record the result or NOT DRIVEN in `fix-log.md`

## Phase 7: Polish & Cross-Cutting

- [X] T015 Run the probe on the changed script on the hidden desktop; save `probe/result.txt`; every driven row PASS
- [X] T016 [P] Write the 447 CHANGELOG entry (Before / Now / Limitation / For maintainers) into `closing-report.md` for the maintainer - the tree has no `## [Unreleased]` section and agents do not create one (implement skill step 5)
- [X] T017 [P] Check `PRIVACY.md` *Installing and uninstalling* (no change expected) and record it in `fix-log.md`
- [X] T018 Independent refute-first review of the diff by an agent; fix findings (severity <= 5) with a re-run of the probe; record in `fix-log.md`
- [X] T019 [P] Add the `- 447-installer-silent-simple:` entry to `specs/FEATURE-HISTORY.md` (and its area index) and write `specs/447-installer-silent-simple/closing-report.md` with the person's steps
- [X] T020 Commit on branch `447-installer-silent-simple` (no push)

## Dependencies & Execution Order

- Phase 1 -> Phase 2 (probe and baseline) -> US1 (script change) -> US2/US3 probe cases and docs -> US4 -> Polish.
- US2, US3 and US4 depend on US1's script change only for the probe run; their documentation tasks (T011, T013) can run in parallel with each other.
- T015 needs T005-T012; T018 needs T015-T017; T019-T020 last.

## Parallel Example

```text
T008 (delete setup/license.txt)  ||  T013 (tools/winget/README.md)  ||  T016 (CHANGELOG.md)  ||  T017 (PRIVACY.md check)
```

## Implementation Strategy

MVP = US1 (the three pages gone, *Install* caption), proven by probe I1/I2. Then US2 (documented
unattended forms, proven by S0-S2/R), US3 (no mode change, documented), US4 (winget docs), polish
and review.
