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

- Refusal = `DBFE_NOT_XBASE` -> the existing "File has unrecognized database format." box; no new string.
- Fit rule = `pos + max(len, read bytes of the type) <= recordSize`, 64-bit.
- `GetMemoField` removed with the memo-file lookup (only it used `fmemo` / `memoBlockSize`).
- `GetCellText` checks the same rule again (empty cell) - defence in depth.

## Work
