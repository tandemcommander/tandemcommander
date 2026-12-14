# Fix log - 482-dbf-record-bounds

Backlog item `db-viewer-reads-past-a-dbf-record-when-field-lengths-exceed` (analysis 2026_12_13 TC-SEC-018).
Maintainer decisions: none (the item has no `## Decisions`).

## Measurement at 36bfabfd (main, before any change)

Sites found at HEAD (by name): `cDBF::cDBF` in `src/plugins/dbviewer/dbflib/dbflib.cpp` (`pos += fld2.length`
for dBase II, `pos += fields[i].len` for the dBase III family and Visual dBase 7, `fieldsCnt =
(fhdr.header_length - sizeof(DBFFILE_HDR) - 1) / sizeof(DBFFILE_FIELD)` and the `DBF7` twin - `size_t`
arithmetic that wraps); `CParserInterfaceDBF::OpenFile` (`malloc(hdr->recordSize)`) and `GetCellText`
(`Record + field->posInRecord`) in `src/plugins/dbviewer/parser.cpp`; `cDBF::GetMemoField` - `grep` finds no
caller anywhere in `src/`.

Reach: `plugins.cfg` `dbviewer=on`; F3 on `*.dbf` -> `CParserInterfaceDBF::OpenFile` -> `new cDBF` ->
`FetchRecord` -> `GetRecord(index, Record)` -> the renderer calls `GetCellText` for every visible cell
(`renpaint.cpp`, `renmain.cpp`), which copies `textLen` bytes from the returned pointer.

Reproduction without the GUI: `probe/harness.cpp` compiles the plug-in's own `dbflib.cpp` with
`cl /fsanitize=address`, allocates the record as `OpenFile` does, calls `GetRecord(0)` and touches, per field,
the bytes `GetCellText` reads (`D` 8, `L` 1, `I`/long/`+` 4, `Y`/`O`/`T`/`@` 8, `B` 8 in FoxPro else 0,
`M`/`G` 0, `C` and others their length). Fixtures from `probe/make_dbf.py`.

```text
python probe\make_dbf.py %TEMP%\tc_dbf_measure\fx
probe\build_harness.cmd D:\Projects\tandemcommander %TEMP%\tc_dbf_measure\head
probe\run_all.ps1 -Exe %TEMP%\tc_dbf_measure\head\harness.exe -Fixtures %TEMP%\tc_dbf_measure\fx
```

Result (`probe/result_harness_before.txt`): 7 x `ASAN heap-buffer-overflow` (`char_past_record`,
`foxpro_char_64k`, `date_short`, `foxpro_cur_short`, `record_size_0`, `dbase7_char_past_record`,
`dbase2_char_past_record`); `header_short` (header length 10) asks for 0x3000002000 bytes (field count
0xFFFFFFFF) - without ASan a NULL `calloc` -> a misleading "out of memory" box; `dbase7_header_short` refused
only through the same failed allocation; the 4 controls (`ok_dbase2`, `ok_dbase3`, `ok_dbase7`, `ok_memo`
with its `.dbt`) open, every read inside the record. The defect is present.

## Decisions (autonomous, see spec Clarifications)

- Refusal = `DBFE_NOT_XBASE`; the viewer then falls back to its CSV reader as for any non-DBF file (see After); no new string.
- Fit rule = `pos + max(len, read bytes of the type) <= recordSize`, 64-bit.
- `GetMemoField` removed with the memo-file lookup (only it used `fmemo` / `memoBlockSize`).
- `GetCellText` checks the same rule again (empty cell) - defence in depth.

## Work

- `src/common/saldbflayout.h` (new, header-only): `SalDbfFieldReadBytes` (the read widths of `GetCellText`),
  `SalDbfHeaderLengthValid`, `SalDbfFieldCountFromHeader` (never wraps), `SalDbfFieldFits`
  (`pos + max(len, read) <= recordSize`, 64-bit, false for 0).
- `src/plugins/dbviewer/dbflib/dbflib.cpp`: `static_assert`s tie the rule's type ids and header sizes to
  `dbflib.h`; the dBase III family / Visual dBase 7 open refuses a record size of 0 and a short header length
  before the field count is computed; after each family's field loop (dBase II too) `FieldsFitRecord`
  refuses a field that does not fit. All refusals are `DBFE_NOT_XBASE`. `GetMemoField`, the memo-file
  lookup (`fmemo`, `memoBlockSize`, the `.dbt` / `.fpt` open) and the unused `strend` macro removed
  (`dbflib.h` likewise).
- `src/plugins/dbviewer/parser.cpp` `GetCellText`: the same rule before reading (empty cell), comment that
  the read widths live in `saldbflayout.h`.
- `src/saltests/dbf482_tests.inc` (`TestDbfLayout482`, 70 checks): read widths per type, header length
  boundaries and every 16-bit header length against the old count, the measured fixtures, boundaries,
  no wrap near 0xFFFFFFFF, and the rule against a brute-force statement over 18 types x FoxPro flag x
  record size / position / length 0..24 (22,500 cases).
  - First run: 1 failure - the brute-force statement accepted an empty field (length 0, read 0) that starts
    past the record end; the rule refuses it (a field cannot start past the record). The rule is the
    stricter one and correct; the brute-force statement got `pos > recordSize -> false` and two checks.

## After

- `.\build.cmd` -> BUILD SUCCEEDED; `saltests.exe` -> `saltests: 658487 checks, 0 failed` (exit 0).
- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- ASan harness on the branch's `dbflib.cpp` (`probe/result_harness_after.txt`): all 9 crafted files
  `refused` with status 2 (`DBFE_NOT_XBASE`; before: 7 overflows, `header_short` a 206 GB request,
  `dbase7_header_short` status 4 = read error after a huge allocation); the 4 controls open and the bytes
  every cell reads are identical to main's dbflib (per-file outputs compared: identical=True x 4).
- GUI probe `probe/dbv482_probe.ps1` on the hidden desktop:
  - First version expected the "File has unrecognized database format." box for a crafted file: 9 FAIL with
    the fix. Cause (measured, then read in `CDatabase::Open`, `data.cpp`): when the DBF reader refuses a
    file, the viewer opens it with its CSV reader - as for every file that is not a DBF - and shows the bytes
    as text; the box appears only if the CSV reader fails too. The spec's first draft was wrong; the spec
    (Clarifications, US1, SC-003), research R5, plan and contract were corrected. The fallback is kept
    (conservative: the viewer's behaviour for any non-DBF file; changing it is outside the item). The
    item's *Expected* "refused (invalid format)" holds for the DBF open (`DBFE_NOT_XBASE`).
  - The probe now judges by the viewer's Properties dialog (`CM_PROPERTIES` 10003, text in 12201): a file
    open as a DBF lists "Header size" / "Record size", one shown by the CSV reader does not.
  - After (`probe/result_after.txt`): **26 PASS / 0 FAIL** - 9 crafted files not opened as a DBF, 4 valid
    files opened as a DBF (dBase II, III, III with `.dbt`, Visual dBase 7), 13 END rows exit 0, no reports;
    registry restored identical.
  - **Negative control** (`probe/result_negative_main.txt`): `main`'s `dbviewer.spl` built in a detached
    worktree (`git worktree add --detach %TEMP%\tc482work\negwt main`, MSBuild of `dbviewer.vcxproj` with
    `OPENSAL_BUILD_DIR=%TEMP%\tc482work\negbuild\`), swapped into the build tree for the run and restored
    (hash identical): **17 PASS / 9 FAIL** - 7 crafted files opened as a DBF (the grid reads past the
    record), `header_short` left the viewer thread busy (the plug-in "rejected to unload" at exit, then the
    probe ended the program), `dbase7_header_short` left the main window not responding (WM_NULL False).
    Worktree removed afterwards.

## Findings fixed on the way

- The short-header hang (`header_short`, `dbase7_header_short`: the program stops responding / cannot
  unload the plug-in on main) is the same cause as the item's underflow and is fixed by the header-length
  check (severity of the item; no separate entry).

## Notes

- `GetRecord` computes `headerSize + index * recordSize` in 32 bits: a table over 4 GB would seek to a
  wrapped offset and show wrong records, but always reads `recordSize` bytes into the record buffer - no
  memory hazard; DBF tables are limited to 2 GB by their writers. Not changed (severity 2, not reachable with
  a real table) - noted only.
- The `min` macro redefinition warning C4005 in `dbflib.cpp` exists on main too.

## Review

- Review 1 (independent, refute-first, 2026-12-14): **no MUST, no SHOULD**. Re-ran the ASan harness on main's
  and the branch's `dbflib.cpp` with the 13 fixtures (reproduced) and 13 of its own (8 crafted: FoxPro `B`
  declared 4, `L` of length 0, FoxPro `I` declared 2, dBase 7 `@` declared 4 and `+` declared 1, dBase II
  date declared 1, only the second field overflowing, dBase II record size 0 - 7 overflow on main, all 8
  refused on the branch; 5 valid incl. Visual FoxPro C/I/Y/T/B/M/_NullFlags and dBase 7 @/O/+/M/L, no
  fields, padding, header length 65535 - identical cell bytes). Checked `SalDbfFieldReadBytes` against
  `GetCellText` line by line. Mutation test of the saltests: 8 altered rules, each fails checks (2-11).
  NOTEs (severity 1): (1) clang-format - 16 comment alignments in `dbf482_tests.inc`, a double blank line
  in `dbflib.cpp`; (2) the `recordSize == 0` test in `SalDbfFieldFits` is redundant (positions start at 1) -
  harmless, kept; (3) the CSV fallback for a refused file - as documented; a dBase II file with record size 0
  and no fields now shows as CSV text instead of an empty table with the "no valid column" box (FR-001
  requires the refusal); (4) the include of `saldbflayout.h` in `saltests.cpp` sits between features 110 and
  111. By the maintainer's rule (a round with only severity 1-3 findings: not fixed, Inbox, close) NOTEs 1
  and 4 became the Inbox item `feature-482-code-not-clang-formatted`; NOTEs 2 and 3 need no change.
