# Fix log - 466-i2-probe-diff-rows

Backlog item `git-client-probe-449-i2-staging-one-line-and-discarding-hunk` (severity 6, source
measure:461). HEAD0 = 37a59df4. No maintainer decisions in the item.

## Measurements before (step 3, on main at 37a59df4, Debug x64, hidden desktop)

Build: `.\build.cmd` -> BUILD SUCCEEDED (incremental, nothing to do).

1. Full probe I2 at HEAD:
   `powershell -File tools\run_on_hidden_desktop.ps1 -Log %TEMP%\tc_i2_head.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\449-git-client-plugin\probe\probe_i2.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -ShotDir %TEMP%\tc_diag_shots"`
   -> **FAIL rows: 0** (LINE-PLUS index 120a4103b9 = expected; LINE-MINUS 70c79d287d = expected;
   DISCARD-HUNK hunk 2 header row 7, file = `git checkout -p`). Copy: `probe/measure_i2_head.txt`.
   The defect as the item describes it is not reproduced at HEAD with the maintainer's current key.
2. Code history: `git log -S"MonoH + Dip(7)"`, `-S"TcGit.RowH"` on
   `src/plugins/gitclient/gcdiffwnd.cpp` -> only d90dc5b2 (449). The row height, the hit test
   (`RowAt`) and the seam never changed after 449; 455 / 458 did not touch them (their diffs of
   `gcdiffwnd.cpp`: async load, trust recheck, wheel, refusal texts, veil in 461).
3. Row diagnostic `probe/diag_rows466.ps1` (I2's start, then for crlf.txt and nofinal.txt: a click
   at every y = 0..519 of the body recording the selection count, then Click-Row at every row):
   `probe/measure_rows_ctx3.txt` - RowH seam 22, dpi 96; crlf.txt: row 0 header (2), rows 4/5 the
   line 10 change, 9 header, 13 `-line 40` (1), 14 `+line 40 changed` (1), 18 header of hunk 3 (1);
   nofinal.txt: header of hunk 2 at row 7. The probe's row map is right at 3 context lines.
4. The probe shares the product's registry key and pins none of the Git Client's diff options.
   `probe/diag_ctx466.ps1` = probe I2 of main up to DISCARD-HUNK with `-Ctx` / `-Sbs` writing
   `GITCLIENT\Options` DiffContext / DiffSideBySide after `Set-Config`. With `-Ctx 2`
   (`probe/measure_i2_ctx2.txt`): LINE-PLUS FAIL "selected 1; index b834ee9ec3", LINE-MINUS FAIL
   "selected 0; index bfb94b4d6f" - **byte for byte the rows of 461** (regress_449_i2*.txt).
   Blob ids computed (python, CRLF lines 1..60): bfb94b4d6f = HEAD, b834ee9ec3 = HEAD without
   `line 50`, 70c79d287d = HEAD without `line 40`, 120a4103b9 = HEAD + `line 40 changed`.
   The diagnostic at context 2 (`probe/measure_rows_ctx2.txt`): row 14 = header of hunk 3 (its only
   change `-line 50`, selection 1), row 13 = context. **The product staged exactly the change the
   click selected.** DISCARD-HUNK passes at context 2 (hunk 2 header row 6).
5. DISCARD-HUNK of 461 ("hunk 2 header row -1", "Discard 1 line?", the file ends `n 12` +
   `n 12 changed`) is not explained by any option tried. All three 461 rows together fit one model
   exactly: the probe clicked at `(r + 0.5) * 34` while the body rows were 22 px:
   - LINE-PLUS: 14.5 * 34 = 493 -> row 22 = `-line 50` (1 line, index b834...) - as in 461;
   - LINE-MINUS: 13.5 * 34 = 459 -> row 20 = context (0 lines, index = HEAD) - as in 461;
   - nofinal.txt (rows 0..12): r = 1..7 land on rows 2, 3, 5, 6, 8, 10, 11 - never row 7 (the
     header); r >= 8 lands beyond the rows (ignored, selection kept) -> the selection is row 11
     `-n 12` -> "Discard 1 line?" and the file gets `n 12` back before `n 12 changed` - as in 461.
   34 px is the diff row height at 144 DPI (GDI, measured here: Consolas -MulDiv(10, dpi, 72) gives
   tmHeight 15 / 23 at 96 / 144 DPI; + MulDiv(7, dpi, 96) = 7 / 11 -> 22 / 34). The key of
   2026-12-10 differed (regress hash E6B1..., today AE16...); this machine has one 96 DPI monitor
   today (EnumDisplayMonitors + GetDpiForMonitor). Not reproducible here: how the seam and the hit
   test came to disagree that day is unknown (both use `RowH()` live; `UpdateHeader` refreshes the
   seam at every click). The probe will no longer trust the seam (FR-004/FR-005).
6. The 449 screenshot `specs/449-git-client-plugin/probe/shots_i2/diff_crlf_before.png` is 449's
   committed file (checkout time 2026-12-10 21:52), not a 461 run - not evidence for 461.

Verdict: the product stages / discards exactly the selected rows; the probe is fragile. Probe-only
fix. `BL verify` recorded "probe side at 37a59df4".

## Finding on the way (severity 5, fixed here): probes I1-I4 open the tester's saved tabs

The key holds `GITCLIENT\OpenTabs` = one saved repository of the maintainer (`OpenTabsActive` 0).
Probes I1-I4 never clear it (461's fix-log: an LFS track landed in a saved repository that way).
The measuring runs above ran with it in the key; the program reopens it only when `RestoreTabs` is
on, and the review found `RestoreTabs` 0 in the key, so whether these runs opened it is not known
(corrected after review 1; the earlier text said they did). Checked afterwards, read-only:
that repository's HEAD / index (2026-12-11), reflog (last entry 2026-12-11), stash (none), and no
work file newer than the runs; `git status` shows only an untracked file from 2026-02-20 -
unchanged. Probe 451 writes its own fixture into OpenTabs before starting - safe, left as it is.

## Implementation (probes only; `git diff main -- src` empty)

- `gc_probe_lib.ps1`: `Set-GcProbeEnv [-PinDiff]` - deletes `GITCLIENT` OpenTabs / OpenTabsActive
  (throws when OpenTabs is still there); `-PinDiff` writes `GITCLIENT\Options` DiffContext 3,
  DiffSideBySide 0, DiffIgnoreWhitespace 0, DiffShowWhitespace 0, DiffTabWidth 4 and deletes
  `GITCLIENT\Window` DiffPlace; logs `Probe environment: ...`. Called after `Set-Config` (and the
  theme value) in I1 (each theme pass), I2 (`-PinDiff`), I3, I4. `Restore-Reg` (delete the key,
  import the backup, hash compare) brings the tester's values back.
- `probe_i2.ps1`:
  - `Measure-RowH` on every diff window `Open-Diff` opens: clicks y = 0..80 at x = 300; the first y
    whose selection count differs from y = 0 is the row height (row 0 = hunk header, row 1 =
    context in every fixture file at 3 context lines); `Click-Row` uses it; each row's facts say
    `row height measured <m> / reported <TcGit.RowH>`; no measurement -> the seam (noted `none`).
  - selection checks before any command: HUNK-<file> and UNSTAGE-HUNK need 2 selected lines;
    LINE-PLUS / LINE-MINUS need 1 and the row map of crlf.txt {9:2, 10:0, 12:0, 13:1, 14:1, 15:0};
    DISCARD-HUNK needs hunk 2's header at row 7, its selection 2 and the row map of nofinal.txt
    {6:0, 7:2, 8:0, 10:0, 11:1, 12:1}. Otherwise the row fails `probe: ... - nothing posted` and
    posts nothing; UNDO then fails `not run` instead of undoing an older operation.
  - test parameters: `-PreSet ctx2|sbs|ws|place|tabs` (a tester's setting written before
    `Set-GcProbeEnv`; `tabs` = a decoy repository `%TEMP%\tc449\decoy` with an unstaged change in
    OpenTabs, checked by the new row DECOY: HEAD, index blob, status, file hash unchanged);
    `-RowHSkew <px>` (added to the measured height - the negative control of the checks).
- Diagnostic scripts of the measurement kept in `probe/` (`diag_rows466.ps1`, `diag_ctx466.ps1`,
  they dot-source 449's `gc_probe_lib.ps1`).
- Static check: PowerShell parser on the five changed scripts -> 0 errors each; all ASCII; I1 / I3 /
  I4 / the library keep their encoding (no BOM) and CRLF.

## analyze

0 CRITICAL / 0 HIGH; three LOW accepted: a fresh key without Git Client options is covered by the
whole-key restore; FR-006 (no product change) is checked by `git diff main -- src` (empty); the
extra `-PreSet ws|place` go beyond the spec's examples (they test FR-001).

## Waiting for the maintainer's program

2026-12-12 12:15 the maintainer started the installed program (`C:\Program Files\Tandem
Commander\tandemcommander.exe`); the probes refuse to run beside it (they share the product's
registry key; 458). The run waited for it to close (a background check, at most 60 min; it was
closed after 85 s), never closed it.

## Measurements after (Debug x64, hidden desktop; every run: registry restored identical)

| Run | Command (probe_i2.ps1 of the branch unless named) | Result |
|---|---|---|
| default | `result_i2_after.txt`, then `result_i2_final.txt` (after the DISCARD-RENAME fix) | 0 FAIL / 0 FAIL; every diff row `row height measured 22 / reported 22`; `Probe environment: saved tabs set aside; diff options DiffContext=3 ...; DiffPlace removed` |
| `-PreSet ctx2` | `result_i2_ctx2.txt` | 0 FAIL (LINE-PLUS 120a4103b9, LINE-MINUS 70c79d287d, hunk 2 header row 7) - the setting that failed the old probe |
| `-PreSet sbs` | `result_i2_sbs_run1.txt`, `result_i2_sbs.txt`, `result_i2_sbs_final.txt` | 2 FAIL (DISCARD-RENAME, DISCARD-BLOCKED - see *Findings fixed on the way*), then 0, then 0 after the fix |
| `-PreSet ws` | `result_i2_ws.txt` | 0 FAIL (ignore-whitespace would refuse every line action) |
| `-PreSet place` | `result_i2_place.txt` | 0 FAIL (a 500 x 350 placement would put the Stage Hunk button under x = 300) |
| `-PreSet tabs` | `result_i2_tabs.txt` | 0 FAIL; DECOY PASS - the decoy repository in OpenTabs: HEAD, index blob, status `M keep.txt`, file hash unchanged |
| `-RowHSkew 12` (negative control of the checks: clicks at 34 px rows, as in 461) | `result_i2_skew12.txt` | HUNK-* and UNSTAGE-HUNK PASS (row 0 still hit); LINE-PLUS / LINE-MINUS FAIL `probe: selection 1 (0), intended 1; row map row 9: 1 not 2, row 13: 0 not 1 - nothing posted`; DISCARD-HUNK FAIL `probe: hunk 2 header row -1 (intended 7) ... nothing posted`, nofinal.txt unchanged; UNDO FAIL `not run` - **the probe reports its own fault and touches nothing**, where the old probe staged `-line 50` and discarded `-n 12` |
| old probe, DiffContext 2 (negative control of the pinning) | `diag_ctx466.ps1 -Ctx 2` = `measure_i2_ctx2.txt` | LINE-PLUS / LINE-MINUS FAIL with the 461 blobs |
| I3 | `result_i3.txt` | 0 FAIL, `Probe environment: saved tabs set aside` |
| I1 | `result_i1.txt` | 2 FAIL HISTORY-TIME-light / -dark (1.66 / 1.63 s against 1 s, Debug) |
| I4 | `result_i4.txt` | 9 FAIL from CHERRY-PICK on ("Apply 1 commit to main?" answered, HEAD unchanged; the rest follow from the state) |
| I1 / I4 of main, saved tabs removed by `control_old466.ps1` (whole key exported, restored, hash identical) | `result_i1_main.txt`, `result_i4_main.txt` | the same 2 / 9 FAIL rows - **not caused by 466**; both are rows of the existing Inbox item `git-client-gui-probes-of-449-451-and-452-fail-rows-on-the` (I1 HISTORY-TIME 1.6-1.9 s; I4 CHERRY-PICK .. CONTINUE, a second question the probe does not answer). 461's run had I4 0 FAIL; no new item (the existing one covers it) |

Checks: `python tools/check_encoding.py --strict` -> TOTAL: 0 finding(s); `git diff main -- src`
empty (no build input changed; `.\build.cmd` BUILD SUCCEEDED at the start); no saltests (no
`src/common` change); PowerShell parser 0 errors on the changed scripts.

## Findings fixed on the way (severity <= 5)

1. Probes I1-I4 opened the tester's saved Git Client tabs (severity 5, data risk of test tooling):
   `Set-GcProbeEnv` sets them aside; before: the maintainer's saved repository stayed in the key
   during the runs and is opened whenever `RestoreTabs` is on (it was unchanged, checked); after:
   `Probe environment: saved tabs set aside` in I1-I4, `-PreSet tabs` DECOY PASS (after review 1
   with `RestoreTabs` 1 and the window's tab count checked, so the row cannot pass vacuously).
2. I2 DISCARD-RENAME raced SIGNOFF's commit (severity 3): 1 of 8 runs (`result_i2_sbs_run1.txt`)
   the window still listed crlf.txt staged and Discard took it ("Discard the changes in 1 file?
   crlf.txt"; a no-op on a committed file, in the fixture), DISCARD-BLOCKED followed. Now the row
   refreshes until the window lists the rename staged and `ren-src.txt` unstaged (as SIGNOFF does
   for its own refresh). After: `result_i2_final.txt`, `result_i2_sbs_final.txt` 0 FAIL.

## Review

### Review 1 (independent agent, refute-first) - no MUST

| # | Finding | Done |
|---|---|---|
| SHOULD 1 | DECOY passes vacuously: the tester's `RestoreTabs` was 0, so the decoy tab was never opened | `-PreSet tabs` also writes `Options\RestoreTabs` 1; the run records `TcGit.Tabs` 2 s after the frame opens and DECOY also needs it to be 1 (fixture only); negative control: a copy of the probe without the set-aside must fail DECOY |
| SHOULD 2 | `diag_rows466.ps1` / `diag_ctx466.ps1` do not set the saved tabs aside | both call `Set-GcProbeEnv` after `Set-Config` (diff options deliberately not pinned there) |
| SHOULD 3 | `control_old466.ps1` backs up to a fixed file name and does not check the export | unique file `tc466_control_<guid>.reg`; export checked (exit code, size) and the script throws before any change; import via `cmd /c reg import` |
| NOTE 4 | DISCARD-RENAME setup race: `git commit` of the setup failed once (`index.lock`) | setup refreshes and waits, retries add / `diff --cached` check / commit and `git mv` (`Wait-Until`), throws when they fail |
| NOTE 5 | the real key holds `GITCLIENT\Options\GitPath` = `C:\tc455_probe\bin\git.exe` (455's slow-git wrapper) - plausibly I1 HISTORY-TIME | `Set-GcProbeEnv` removes `GitPath` for the run (restored with the key); the maintainer's key is not changed by the run: Inbox item `a-git-client-probe-left-its-slow-git-wrapper-as-gitpath-in` (severity 6, person removes the value, agent finds the leak) |
| NOTE 6 | "the measuring runs restored the saved repository" is not shown (`RestoreTabs` 0) | reworded in this log and in the spec's *Background* |
| NOTE 7 | `Measure-RowH`'s mismatch path is never exercised; a mismatch is only logged | new row ROWH: PASS only with at least one measurement and every measured height equal to `TcGit.RowH` |

All changed scripts: PowerShell parser 0 errors.

Re-runs after the fixes (`result_*_r2*.txt`):

| Run | Result |
|---|---|
| I2 default (`result_i2_r2.txt`) | 0 FAIL; ROWH PASS (19 diff windows measured, no mismatch); `Probe environment: saved tabs set aside; GitPath removed; diff options ...; DiffPlace removed` |
| I2 `-PreSet tabs` (`result_i2_r2_tabs.txt`) | 0 FAIL; DECOY PASS - tabs at the start 1 with `RestoreTabs` 1; decoy HEAD / index / status / file hash unchanged |
| I2 `-PreSet ctx2` (`result_i2_r2_ctx2.txt`) | 0 FAIL; ROWH PASS |
| negative control of DECOY: a copy under `%TEMP%\tc466neg\probe` whose library skips the delete of OpenTabs (and its throw), `-PreSet tabs` (`result_i2_r2_tabs_negctl.txt`) | 1 FAIL: DECOY `tabs at the start 2` - the decoy was opened, so the row is no longer vacuous (the decoy repository stayed unchanged: the probe acts only on the fixture's tab) |
| I3 / I1 / I4 (`result_i3_r2.txt`, `result_i1_r2.txt`, `result_i4_r2.txt`) | 0 / 0 / 0 FAIL. I1 HISTORY-TIME now PASS with `GitPath` removed (before: 1.66 / 1.63 s through the 455 wrapper) - supports NOTE 5. I4 CHERRY-PICK PASS this time (the earlier 9 FAIL were the same on main; the existing Inbox item covers it) |

Every run: registry restored, identical.

### Review 2 (independent agent, refute-first) - no MUST

It re-ran I2 (0 FAIL, ROWH 19 x 22/22, registry identical), a negative control of its own (the
branch probe with the diff options not pinned, `-PreSet ctx2`: LINE-PLUS / LINE-MINUS /
DISCARD-HUNK fail `probe: ... nothing posted`, UNDO `not run`; LINE-PLUS is caught only by the row
map - the count check alone would pass it), fed ROWH a 22/34 pair offline (fails as it should),
checked the registry names against `gcconfig.cpp`, the product's paint / hit test / seam all use the
live `RowH()`, and every review-1 fix.

| # | Finding | Severity | Done |
|---|---|---|---|
| SHOULD 1 | `control_old466.ps1` never deletes its export of the whole key (stored passwords included) after a restore checked identical; one export of this run (`%TEMP%\tc466_control_backup.reg`, 12:46, the version before review 1) was left | 4 | the script deletes the export once the restore is identical and prints its path otherwise; this run's leftover export deleted (it was this run's own file; the restore had been checked identical) |
| NOTE 2 | DECOY samples the tab count once, 2 s after the history loads; a slow restore could open the decoy later | 2 | the count is sampled again just before the exit; DECOY needs 1 at both |
| NOTE 3 | the spec calls context 2 "the measured cause"; it is a reproduced trigger of the LINE rows, the 34 / 22 px model alone explains DISCARD-HUNK | 1 | reworded (User Story 1 *Why this priority*) |
| NOTE 4 | the row-height scan clicks x = 300, y = 0..80 without the new checks; a hunk button at x = 300 would be pressed | 2 | no change: the scan stops at the first y past row 0 (row 0 = the hunk header, row 1 = a context line), and HUNK-* already click row 0 at x = 300 - the scan adds no row the probe did not click before; `DiffPlace` is removed, so the window has the probe's size; it can act only on the fixture |

Re-runs after the fixes: `result_i2_r3_tabs.txt` 0 FAIL, DECOY PASS `tabs at the start 1, at the end 1`;
the DECOY negative control (`%TEMP%\tc466neg\probe` copy of the new probe, the set-aside of OpenTabs
removed) `result_i2_r3_tabs_negctl.txt` 1 FAIL: DECOY `tabs at the start 2, at the end 2`. Registry
restored identical in both (SHA-256 74295A88... before and after, the value review 2 saw). Two
earlier launches of these runs hung: my command line left out the mandatory `-Exe`, so PowerShell
waited for the parameter on the hidden desktop (0.35 s CPU, no output, no registry backup, no program
started); their process trees were ended and the runs repeated with `-Exe` and a stall watchdog.

### Review 3 (independent agent, refute-first) - no MUST

It re-ran I2 (0 FAIL, ROWH 19 x 22/22, registry identical 74295A88...), the fix-log's main
measurement as a negative control (`diag_ctx466.ps1 -Ctx 2`: LINE-PLUS b834ee9ec3 / LINE-MINUS
bfb94b4d6f, byte for byte 461's rows; DISCARD-HUNK passes there, header row 6), checked the 34 / 22 px
model by hand against all three 461 rows, confirmed FR-001 is complete (the diff window reads exactly
the six values the probe pins or removes, `gcdiffwnd.cpp`), the hunk buttons sit at the right of the
header row, out of x = 300, and the review-1 / review-2 fixes.

| # | Finding | Severity | Done |
|---|---|---|---|
| SHOULD 1 | I1-I4 (and the two diag scripts) delete their key backup even when `Restore-Reg` reports a failed or non-identical restore, and the run does not fail; with `Set-GcProbeEnv` removing the tester's tabs / `GitPath` and pinning diff options, a failed restore would lose them with the backup | 4 | all six: the backup is deleted only after a restore checked identical; otherwise `Registry: NOT restored identical - the backup is kept: <file>` and the run counts a failure (`FAIL rows` >= 1 in I1-I4 when no other row failed; the two diag scripts only print the line - review 4, NOTE 1 / 2). Checked offline by running the new lines with a stubbed `Restore-Reg`: `$false` -> backup kept, fails 1; `$true` -> deleted, fails 0 |
| NOTE 2 | `specs/457-git-sign-in-credentials/probe/flicker.ps1` opens the Git Client with the tester's saved tabs in the key (the 461 hazard; Clarification Q5 checked only 451) | 3 | `Set-GcProbeEnv` after its `Set-Config`; its restore keeps the backup the same way |
| NOTE 3 | DISCARD-RENAME's refresh wait discards its result - a timeout would let the old race back silently | 1 | when the lists never show the rename staged and `ren-src.txt` unstaged in 15 s, the row fails `probe: ... - nothing posted` and posts nothing |

PowerShell parser: 0 errors on the seven changed scripts (also PowerShell 5.1 for probe_i2);
`check_encoding.py --strict` TOTAL: 0.

Re-runs after the fixes (`result_*_r4.txt`, Debug x64, hidden desktop, a stall watchdog): I2 0 FAIL
(80 s), I1 0 FAIL (110 s), I3 0 FAIL, I4 0 FAIL, 457 `flicker.ps1` ran to the end (`Probe environment:
saved tabs set aside; GitPath removed`, `exit: the program ended`); registry restored identical in
all five (74295A88... before and after), no `tc449_reg_*` backup left in `%TEMP%`.

### Review 4 (independent agent, refute-first) - no MUST, only severity 1-2 findings

It re-ran I2 at b23736d8 (0 FAIL: LINE-PLUS 120a4103b9, LINE-MINUS 70c79d287d, DISCARD-HUNK header row
7 = `git checkout -p`, DISCARD-RENAME through the new branch; ROWH 19 x 22/22; registry identical
74295A88..., no backup left), ran the new `finally` lines offline with a stubbed `Restore-Reg`
(failed: exit 1, backup kept; identical: exit 0, deleted), checked `Out` returns nothing into
`Restore-Reg`'s result, `flicker.ps1` resolves `Set-GcProbeEnv`, every other Git Client probe
(451-463) handles `OpenTabs` itself, the product's paint / hit test / seam use the live `RowH()`, the
parser (10 scripts, 0 errors) and the encoding guard (TOTAL 0).

| # | Finding | Severity | Done |
|---|---|---|---|
| NOTE 1 | I1-I4: exit code / `FAIL rows` = max(`$fails`, FAIL rows), so with other FAIL rows a failed restore shows only in its printed line | 2 | Inbox (memory rule: a round with only severity 1-3 findings closes the run) - added to the *Expected* of `a-git-client-probe-left-its-slow-git-wrapper-as-gitpath-in` (same area: probe restore) |
| NOTE 2 | the diag scripts always exit 0, so their `$fails++` has no effect; the review-3 row above said "all six count a failure" | 1 | the review-3 row corrected; the code part in the same Inbox item |
| NOTE 3 | more 455b leftovers in the real key (`AllowForcePush 1`, `BackgroundFetchMinutes 60`, ...) and two whole-key exports `%TEMP%\tc455b_reg_*.reg` of 2026-12-07 | out of scope | added to the Inbox item's *Evidence* / *Expected* (the person checks the values, deletes the exports); nothing changed by the run |

## Owed to a person

One line of `manual-checks-owed-before-the-next-release`: the diff window at 150 % display
scaling, one and two monitors (stage one line, discard a hunk; probe I2's row heights equal).
The maintainer's own key: remove the leaked `GitPath`, check the other 455b values and delete the two
455b exports in `%TEMP%` - the person part of Inbox item
`a-git-client-probe-left-its-slow-git-wrapper-as-gitpath-in` (the run changed none of them).
