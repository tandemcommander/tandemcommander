# Research - 466

## R1 Is the product or the probe wrong?

- Decision: the probe. The product is not changed.
- Rationale: at 37a59df4 the full I2 passes (0 FAIL, `probe/measure_i2_head.txt`); the row
  height, hit test and `TcGit.RowH` seam are unchanged since 449 (`git log -S` on `gcdiffwnd.cpp`);
  a click scan confirms the probe's row map at 3 context lines (`probe/measure_rows_ctx3.txt`);
  with DiffContext 2 in the key the old probe fails LINE-PLUS / LINE-MINUS with the exact 461 blobs
  and the scan shows that the product staged the clicked row's change
  (`probe/measure_i2_ctx2.txt`, `probe/measure_rows_ctx2.txt`).
- Alternatives: a person's click on a real screen (the item's *Expected*) - adds nothing the scan
  does not show; the 150 % display case is a release-checklist line.

## R2 The 461 DISCARD-HUNK pattern

- Decision: guard against it by calibrating the row height on the window; not reproducible today.
- Rationale: the three 461 rows fit exactly one model: clicks at `(r + 0.5) * 34` against 22 px rows
  (34 = Consolas 10 pt at 144 DPI, 23, + MulDiv(7, 144, 96) = 11; 22 at 96 DPI). LINE-PLUS -> row 22
  (`-line 50`, 1 line, index = HEAD without line 50 = b834ee9ec3); LINE-MINUS -> row 20 (context,
  0 lines); nofinal.txt: no click reaches row 7 (the hunk 2 header), the last click inside the rows
  selects row 11 (`-n 12`) -> "Discard 1 line?" and the file keeps `n 12 changed` after `n 12`.
  The machine today has one 96 DPI monitor; the key of 2026-12-10 differed (hash E6B1... vs AE16...).
- Alternatives: trust the seam (status quo - the fault looked like a product defect); add a
  product seam reporting the hit row (a product change for a probe, rejected - FR-006).

## R3 How to calibrate

- Decision: after the diff window loads, click at x = 300 for y = 0, 1, 2, ... (at most 80 px) and
  take the first y whose selection count differs from the count at y = 0 as the row height. Row 0
  is always a hunk header (selects the hunk's changes) and row 1 a context line (selects nothing) in
  every fixture file at 3 context lines.
- Rationale: independent of any seam, any DPI and any font; ~22 clicks per window.
- Alternatives: read `GetDpiForWindow` and recompute the font height (duplicates product logic).

## R4 Options to pin

- Decision: `GITCLIENT\Options` DiffContext 3, DiffSideBySide 0, DiffIgnoreWhitespace 0,
  DiffShowWhitespace 0, DiffTabWidth 4; delete `GITCLIENT\Window` value DiffPlace; delete
  `GITCLIENT` values OpenTabs and OpenTabsActive. All restored by `Restore-Reg` (deletes the key and
  imports the backup).
- Rationale: `gcconfig.cpp` loads exactly these into every new diff window; the code page is not
  stored.

## R5 Saved tabs in I1-I4

- Decision: `Set-GcProbeEnv` removes OpenTabs / OpenTabsActive in all four; probe 451 already
  writes its own fixture into OpenTabs, so it is left as it is.
