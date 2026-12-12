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
The measuring runs above ran with it restored next to the fixture. Checked afterwards, read-only:
that repository's HEAD / index (2026-12-11), reflog (last entry 2026-12-11), stash (none), and no
work file newer than the runs; `git status` shows only an untracked file from 2026-02-20 -
unchanged. Probe 451 writes its own fixture into OpenTabs before starting - safe, left as it is.

## Implementation

(see below)
