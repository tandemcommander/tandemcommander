# Tasks: SFTP - the approved host key is the only key a later round accepts

**Input**: Design documents from `specs/487-sftp-hostkey-approval/`
**Prerequisites**: plan.md, spec.md, research.md, data-model.md, contracts/hostkey-approval.md, quickstart.md

Tests are part of the project's working method (saltests for the pure rule, the GUI probe).

## Phase 1: Setup

- [X] T001 Start `specs/487-sftp-hostkey-approval/fix-log.md` with the measurement of step 3 (probe `result_before.txt`, 7 PASS / 3 FAIL) and the commands

## Phase 2: Foundational (the pure rule)

- [X] T002 Create the header-only rule `SalSshHostKeyApprovalCovers` and `SalSshHostKeyAskAsChanged` in `src/common/salsshhostkey.h` (UTF-8 BOM, SPDX header, contract `contracts/hostkey-approval.md`)
- [X] T003 [P] Write the checks in `src/saltests/sshhostkey487_tests.inc` (NULL / empty approval, other host, other port, other key, a prefix and an extension of the key, case of the host, the same key; the changed-variant rule) with a negative control function (the flag rule before 487: any key) shown to fail the swap cases; include it and call `TestSshHostKey487()` in `src/saltests/saltests.cpp`

## Phase 3: User Story 1 - a swapped key never receives the credentials (P1)

**Independent test**: probe rows SWAP-ONCE and SWAP-TRUST.

- [X] T004 [US1] Replace `BOOL TrustHostKeyOnce` in `src/plugins/sftp/session.h` by the approval (`ApprovedHostKeyB64`, `ApprovedHost`, `ApprovedPort`, `ApprovedHostKeyFingerprint`) and `PendingHostKeyB64`; remove `CSFTPHostKeyPrompt::KeyB64`; declare `ClearHostKeyApproval()`
- [X] T005 [US1] In `src/plugins/sftp/session.cpp` initialise the new members in the constructor, free them in the destructor, add `ClearHostKeyApproval()`
- [X] T006 [US1] In `CSFTPSession::EvaluateHostKey` (`src/plugins/sftp/session.cpp`) accept a non-matching key only when `SalSshHostKeyApprovalCovers`; otherwise log (when an approval exists), fill `HostKeyInfo` with the warning variant by `SalSshHostKeyAskAsChanged` and the approved fingerprint as the previous one, keep the whole blob in `PendingHostKeyB64`
- [X] T007 [US1] In `CSFTPSession::Connect` (`src/plugins/sftp/session.cpp`) clear the approval at the start; on *Trust* store `PendingHostKeyB64`; on *Trust* or *Once* move the pending key into the approval with host, port and fingerprint; fail closed when no pending key exists; the approval is set whatever `Trust` returns (a store that cannot record the key still approves exactly that key, spec Edge Cases)

## Phase 4: User Story 2 - an unchanged server connects as before (P1)

**Independent test**: probe rows SAME-ONCE and SAME-TRUST.

- [X] T008 [US2] Build (`.\build.cmd`), run saltests, run the probe `specs/487-sftp-hostkey-approval/probe/sftp487_probe.ps1` -> `result_after.txt`; the SAME rows stay PASS, the SWAP rows turn PASS

## Phase 5: User Story 3 - approving the new key too goes on (P2)

**Independent test**: probe row SWAP-TWICE.

- [X] T009 [US3] Check SWAP-TWICE in `result_after.txt`: two dialogs (A, then B in the warning variant), connected, the password reached B only after B was approved

## Phase 6: Polish

- [X] T010 Negative control: the probe on a build with the approval check replaced by the old flag rule (in a copy or a reverted working change that is not committed) fails SWAP rows again; record in `specs/487-sftp-hostkey-approval/fix-log.md`
- [X] T011 [P] Encoding guard `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`; FR-007: `git diff main -- src/plugins/sftp/lang src/plugins/sftp/sftp.rc src/plugins/sftp/sftp.rc2` is empty (no UI text changed, no `.slt` refresh)
- [X] T012 [P] Run feature 477's SFTP probe as a regression of the connect path (`specs/477-sftp-view-cache-escape/probe/sftp477_probe.ps1`) and record it
- [X] T013 Complete `specs/487-sftp-hostkey-approval/fix-log.md` (before / after, commands, results)

## Dependencies

T001 -> T002 -> T003; T002 -> T004 -> T005 -> T006 -> T007 -> T008 -> T009 -> T010; T011, T012 after T008.
US2 and US3 are validated by the same build as US1 (one change in one function pair).

## Parallel opportunities

T003 alongside T004-T007 (different files); T011 and T012 alongside each other.

## Implementation strategy

MVP = US1 (T002-T007) - it is the defect; US2 and US3 are its regression and completion checks.
