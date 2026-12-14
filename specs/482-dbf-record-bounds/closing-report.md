# Closing report - 482-dbf-record-bounds
Backlog item: db-viewer-reads-past-a-dbf-record-when-field-lengths-exceed - DB Viewer reads past a DBF record when field lengths exceed the record size
Outcome: closed

## What changed

- `src/common/saldbflayout.h` (new, header-only): the rule - `SalDbfFieldReadBytes` (the bytes
  `GetCellText` reads per field type), `SalDbfHeaderLengthValid`, `SalDbfFieldCountFromHeader` (never
  wraps), `SalDbfFieldFits` (`pos + max(len, read) <= recordSize`, 64-bit).
- `src/plugins/dbviewer/dbflib/dbflib.cpp` / `dbflib.h`: the open refuses (`DBFE_NOT_XBASE`) a record size of
  0, a header length below header + terminator (before the field count), and any field that does not fit -
  for dBase II, the dBase III family and Visual dBase 7; `static_assert`s tie the rule to `dbflib.h`.
  `cDBF::GetMemoField` (no caller; unbounded copy, `*dataSize--`) and the `.dbt` / `.fpt` lookup only it used
  removed.
- `src/plugins/dbviewer/parser.cpp` `GetCellText`: checks the same rule before reading (empty cell).
- `src/saltests/dbf482_tests.inc` + `saltests.cpp`: `TestDbfLayout482`, 70 checks.
- What the user sees for a refused file: the viewer's existing fallback for every non-DBF file - the CSV
  reader shows its bytes as text (the "unrecognized database format" box only when that fails too).

## Measurements (before / after, commands)

- ASan harness (`probe/make_dbf.py`, `probe/build_harness.cmd`, `probe/run_all.ps1`, compiling the plug-in's
  own `dbflib.cpp` with `/fsanitize=address` and touching what `GetCellText` reads): main
  (`probe/result_harness_before.txt`) 7 heap-buffer-overflows, `header_short` a 206 GB allocation request,
  `dbase7_header_short` a read error after a huge allocation -> branch (`probe/result_harness_after.txt`) all 9
  crafted files refused with status 2, the 4 controls open with byte-identical cells.
- GUI probe `probe/dbv482_probe.ps1` on the hidden desktop: main's `dbviewer.spl` (worktree build, swapped in
  and restored by hash) 17 PASS / 9 FAIL (`probe/result_negative_main.txt`: 7 crafted files opened as a DBF,
  2 hangs) -> branch 26 PASS / 0 FAIL (`probe/result_after.txt`); registry restored identical both times.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- `.\build.cmd` -> BUILD SUCCEEDED (Debug x64). No UI string changed: no `.slt` refresh, no `build.cmd full`
  needed.
- `saltests.exe` -> `saltests: 658487 checks, 0 failed`.
- Probe 26 / 0; negative control 17 / 9.

## Reviews (findings and what was done)

- Review 1 (refute-first): no MUST, no SHOULD; re-ran the harness with 13 more fixtures of its own (7 more
  overflows on main, all refused on the branch; 5 more valid files byte-identical) and mutated the rule 8
  ways (each caught by the saltests). Four severity-1 NOTEs: clang-format alignment / a double blank line and
  the include placement -> Inbox item `feature-482-code-not-clang-formatted` (the maintainer's rule for
  rounds with only severity 1-3 findings); a redundant `recordSize == 0` test (harmless, kept); the CSV
  fallback (documented; a dBase II file with record size 0 and no fields now shows as CSV text).

## Owed to a person (the lines added to the release checklist)

- None to the release checklist (every row was driven on the hidden desktop).
- The CHANGELOG has no `## [Unreleased]` section (the tree is prepared for 0.6.0); add this entry under the
  next release's heading:

  ```text
  - **A crafted .dbf file showed program memory or hung the Database Viewer** (feature 482).
    - **Before:** F3 on a .dbf whose header declares fields longer than its records (or a record size of 0,
      or a header too short for itself) showed bytes of other program memory in the grid, could crash the
      program, or left the viewer hanging.
    - **Now:** such a file is not opened as a database table; the viewer shows it as it shows every file
      that is not a DBF (as text). Well-formed dBase, FoxPro and Visual dBase files open as before. The
      viewer no longer opens the memo file (.dbt / .fpt) beside a table - memo fields were always shown as
      "memo". Limit: a dBase II table with no fields and a record size of 0 is now shown as text.
  ```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- The short-header hang (main: the viewer thread or the main window stopped responding on `header_short` /
  `dbase7_header_short`) - same cause as the item's underflow, fixed by the header-length check.

## New Inbox items (slug - title)

- feature-482-code-not-clang-formatted - Feature 482 code not clang-formatted (DBF layout tests, dbflib blank line)
