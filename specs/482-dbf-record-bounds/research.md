# Research - 482 DBF record bounds

## R1 - What the viewer reads per field type

Decision: the widths of `CParserInterfaceDBF::GetCellText` (`src/plugins/dbviewer/parser.cpp`) at 36bfabfd:
`D` 8 (`lstrcpyn` of `text`, `text + 4`, `text + 6`: up to byte 7), `L` 1, `I` 4, Visual dBase long
(internal type 1) 4, `+` 4, `Y` 8, `B` 8 in FoxPro files (a double) else 0 ("memo"), `O` 8, `T` 8, `@` 8,
`G` / `M` 0 ("memo"), `C` its length (`memchr` over `len`), every other type its length (the default
branch returns `text` with `textLen = len`, and the renderer copies `textLen` bytes).
Rationale: the check must cover exactly what is read. Alternatives: checking only `pos + len` - misses a
`D` / `Y` / `I` field declared shorter than its read (measured: `date_short.dbf`, `foxpro_cur_short.dbf`).

## R2 - What must fit

Decision: `pos + max(len, readBytes(type)) <= recordSize`, computed in 64 bits.
Rationale: a well-formed writer always lays fields inside the record (`recordSize = 1 + sum(len)` or more);
the read width covers short fixed-width declarations. Refusing on the declared length alone for a memo
field that would never be read is a corrupt layout anyway. Alternative: read width only - accepts
layouts no writer produces; rejected as less conservative.

## R3 - Header length

Decision: dBase III family `header_length >= 32 + 1`, Visual dBase 7 `>= 68 + 1`; checked before the
field-count division (the old expression `header_length - sizeof(...) - 1` is `size_t` and wraps:
measured 0xFFFFFFFF fields, a 206 GB `calloc`). dBase II has a fixed header (521) - no check.

## R4 - GetMemoField

Decision: remove it and the memo-file lookup in the constructor (`fmemo`, `memoBlockSize`): `grep`
finds no caller of `GetMemoField` in the tree; the lookup only feeds it. Memo cells show `memo` from the
record (unchanged). Alternative: fix the dBase III branch (bound, `(*dataSize)--`) - keeps dead, untested
code that parses a second untrusted file.

## R5 - Refusal status

Decision: `DBFE_NOT_XBASE` -> `psUnknownFile`. `CDatabase::Open` (data.cpp) then tries the CSV reader, as
for every file the DBF reader refuses; only when that fails too the box `IDS_DBFE_NOT_XBASE` "File has
unrecognized database format." appears. Measured with the probe (first run expected the box: 9 FAIL with the
fix - the file was shown as text). The fallback is kept. No new string.

## R6 - Defence in depth in GetCellText

Decision: `GetCellText` evaluates the same rule (`SalDbfFieldFits`) and returns an empty cell when it
fails - unreachable after the open's check, but keeps a future reader change from reopening the hole.
