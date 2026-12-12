# Tasks: Git Client probe I2 - diff rows that do not depend on the tester's settings

**Input**: `specs/466-i2-probe-diff-rows/` (spec.md, plan.md, research.md, data-model.md, quickstart.md)
**Tests**: the probes are the tests; the negative control is required (FR-007).

## Phase 1: Setup

- [X] T001 Start `specs/466-i2-probe-diff-rows/fix-log.md` with the measurements of step 3 (commands, results, the 34/22 px analysis, the saved-tab finding)

## Phase 2: Foundational

- [X] T002 Add `Set-GcProbeEnv [-PinDiff]` to `specs/449-git-client-plugin/probe/gc_probe_lib.ps1`: deletes `GITCLIENT` values OpenTabs / OpenTabsActive; with `-PinDiff` writes `GITCLIENT\Options` DiffContext 3, DiffSideBySide 0, DiffIgnoreWhitespace 0, DiffShowWhitespace 0, DiffTabWidth 4 and deletes `GITCLIENT\Window` value DiffPlace; logs one `Probe environment:` line

## Phase 3: User Story 1 - the tester's settings do not break I2 (P1)

**Independent test**: `probe_i2.ps1 -PreSet ctx2` and `-PreSet sbs` -> 0 FAIL, registry identical.

- [X] T003 [US1] In `specs/449-git-client-plugin/probe/probe_i2.ps1` call `Set-GcProbeEnv -PinDiff` after `Set-Config` (and after the `Theme Mode` value)
- [X] T004 [US1] Add the test parameter `-PreSet <none|ctx2|sbs|ws|place|tabs>` to `probe_i2.ps1`: writes the simulated person's setting into the key before `Set-GcProbeEnv` (ctx2: DiffContext 2; sbs: DiffSideBySide 1; ws: DiffIgnoreWhitespace 1; place: a small DiffPlace; tabs: a decoy repository in OpenTabs, see T009)

## Phase 4: User Story 2 - a wrong click is a probe fault (P2)

**Independent test**: the probe log shows measured and reported row heights; a forced mismatch fails a row with "selection not as intended" and posts nothing.

- [X] T005 [US2] In `probe_i2.ps1` add `Calibrate-Rows $Dw` (click scan y = 0..80 at x = 300; first y whose selection differs from y = 0) and cache the measured height per window; `Click-Row` uses it
- [X] T006 [US2] In `probe_i2.ps1` every clicking row (HUNK-<file>, LINE-PLUS, LINE-MINUS, UNSTAGE-HUNK, DISCARD-HUNK) checks the selection count against the intended one before posting 104 / 105 / 106 (LINE / DISCARD rows also the neighbouring rows' counts - the row map); on mismatch it posts nothing and fails with `probe: selection <n>, intended <m> - nothing posted`; the facts name `row height measured <a> / reported <b>`
- [X] T007 [US2] Add the test parameter `-RowHSkew <px>` to `probe_i2.ps1` (adds px to the measured height, a negative control of T006): with a skew the clicking rows fail with the probe message and the fixture's index / files stay as they were

## Phase 5: User Story 3 - probes never touch saved repositories (P2)

**Independent test**: `-PreSet tabs` with a decoy repository: the decoy is unchanged (HEAD, index, status, file hashes).

- [X] T008 [P] [US3] Call `Set-GcProbeEnv` after `Set-Config` in `specs/449-git-client-plugin/probe/probe_i1.ps1`, `probe_i3.ps1`, `probe_i4.ps1`
- [X] T009 [US3] In `probe_i2.ps1` with `-PreSet tabs`: create a decoy repository `%TEMP%\tc449\decoy` (one commit, one modified file) and write it into OpenTabs; a row DECOY at the end compares its HEAD, index blob, status and file hash with the values before

## Phase 6: Polish

- [X] T010 Run the probes on the hidden desktop (quickstart): I2 default, `-PreSet ctx2`, `sbs`, `ws`, `place`, `tabs`, `-RowHSkew 12`; I1, I3, I4; results in `specs/466-i2-probe-diff-rows/probe/result_*.txt`
- [X] T011 Negative control: `probe/diag_ctx466.ps1 -Ctx 2` (probe of `main`) -> LINE-PLUS / LINE-MINUS FAIL; recorded in fix-log
- [X] T012 Encoding guard `python tools/check_encoding.py --strict` -> TOTAL: 0; `.\build.cmd` -> BUILD SUCCEEDED (no source change)
- [X] T013 fix-log: before / after, commands, results; release-checklist line for the 150 % display check

## Dependencies

T001 -> T002 -> (T003, T004) -> (T005, T006, T007) -> T009; T008 after T002 (parallel with US1/US2); T010-T013 last.

## Parallel opportunities

T008 (other probe files) runs in parallel with T003-T007 (probe_i2.ps1).

## Implementation strategy

MVP = US1 (T002-T004): it alone makes I2 pass under the measured cause. US2 then guards against the unreproduced row-height case, US3 removes the data risk.
