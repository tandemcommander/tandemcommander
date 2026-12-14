# Fix log - 488-rpm-cpio-bounds

Backlog item `tar-a-crafted-rpm-or-an-empty-cpio-name-reads-out-of-bounds` (analysis 2026_12_13
TC-SEC-017 parts 1 and 2, TC-SEC-056). No maintainer decisions.

## Before (HEAD 5c88c416, Debug x64 build of HEAD)

Probe `probe/rpm488_probe.ps1` with fixtures `probe/mkrpm488.py`, hidden desktop:

```text
powershell -File tools\run_on_hidden_desktop.ps1 -Log <scratch>\result_before.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File <scratch>\rpm488_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Lib specs\098-long-path-overruns\probe\fix_probe_lib.ps1"
```

`probe/result_before.txt` (25 rows; the binary cpio fixture lacked the 10240-byte padding the plug-in
needs - fixed, rows rerun in `probe/result_before2.txt` together with SIG-EDGE, whose verdict the
first version misjudged as a crafted row): PASS 18 / FAIL 32 in total.

- Crashes (access violation, bug report): F3 on VIEW-STR-FAR (STRING offset 0x7FFFFFF0),
  VIEW-I64-COUNT (INT64 count 0x02000000), VIEW-I16-WRAP (INT16 offset 0xFFFFFFFE),
  VIEW-SIG-STR-FAR - all in `CRPM::CRPM` (`PrintIndexEntry`); opening OPEN-CPIO-NEWC-NAME0,
  -ODC-NAME0, -BIN-NAME0, OPEN-RPMCPIO-NEWC-NAME0 (a member with name size 0) - 8 crashes.
- Hangs (no response, no box): VIEW-IDX-HUGE (index count 0xFFFFFFFF), VIEW-SEC-HUGE (section
  0xFFFFFFF0), VIEW-SIG-IDX-HUGE - 3.
- Heap bytes in the dump: VIEW-BIN-PAST (64 bytes from 4 before the end: guard bytes FD then heap),
  VIEW-STR-NONUL (`ZZZZ` + FD bytes), VIEW-ARR-PAST, VIEW-SIG-BIN-PAST (a `C:\WINDOWS\system32`
  path from the heap), VIEW-SIG-STR-NONUL - 5.
- VIEW-SEC-PAST / VIEW-SIG-SEC-PAST (section larger than the file): two or three boxes
  "Error reading archive file:" / "Premature end of file encountered." - not a memory defect.
- Controls: VIEW-OK / VIEW-EDGE / VIEW-SIG-EDGE open but FAIL on one value: the I18N summary
  `Probe package of feature 488` is printed as the single hex byte `50` (finding F1 below);
  OPEN-CPIO-NEWC/ODC/BIN-OK, OPEN-RPMCPIO-NEWC-OK PASS.

## Decisions (spec Clarifications)

Damaged entry: tag/type/offset/count printed, Data `damaged entry - its data lies outside the header
section`. Header sizes: rpm's limits (0xFFFF entries, 0x0FFFFFFF bytes) and the bytes left in the
file, refused with the existing "Corrupted file header record." box before allocation. cpio name size
0 refused with the same existing box. No new UI string, no `.slt` refresh.

## Findings fixed on the way (severity 5 or less, rule 11)

- F1 (severity 2): an `RPM_I18NSTRING_TYPE` entry (e.g. the package summary) was printed as Count raw
  bytes - one hex byte for a one-locale summary. rpm stores it as Count NUL-terminated strings; now
  printed and bounded as a string array. Probe rows VIEW-OK / -EDGE: `50` -> the summary text.
- F2 (severity 2): a failed signature header showed a second "Error reading archive file:" box
  after the header reader's own box (`RPMReadSignature`). Dropped. Probe VIEW-SIG-SEC-PAST.

## Implementation

- `src/common/salrpmbounds.h` (new, header-only): `SalRpmHeaderSizesFit` (<= 0xFFFF entries, <= 0x0FFFFFFF
  bytes, index x 16 + section <= bytes left), `SalRpmElementSize`, `SalRpmEntryFits` (fixed types by
  offset + count x size in 64 bits; STRING by a NUL inside; STRING_ARRAY / I18N by count strings each ending
  inside; never reads at or past the section's end), `SalCpioNameSizeValid` (1..10000).
- `rpm/rpmview.cpp`: `RPMReadHeader` refuses before allocating (box `IDS_CPIOERR_HEADER`, title RPM Error;
  viewer and panel paths); `PrintIndexEntry` takes the section size and prints `damaged entry - its data
  lies outside the header section` for an entry that does not fit; I18N printed as a string array (F1);
  `RPMReadSignature` no longer adds a second box (F2); static_assert of the type constants.
- `untar.cpp` `ReadCpioName`: `SalCpioNameSizeValid` instead of `> 10000`; `memcpy` of the known size.
  `tar.h` includes the header.
- `compress/uncompress.cpp`: the whole `PrefixTab` cleared at start and on CLEAR; `MaxBitsNumber < 9`
  refused with `IDS_GZERR_BADFLAGS`.
- `saltests` `TestRpmBounds488` (`src/saltests/rpmbounds488_tests.inc`): boundaries, wraps, the probe's
  crafted values, and a brute force of 105,912 cases (sections of 0..6 bytes, every NUL pattern, types
  0..11, offsets and counts 0..size+2, plus huge values) against a byte-by-byte statement of the viewer's
  reads, each section placed before a PAGE_NOACCESS page (a read past it would crash saltests).
- Probe: rows OPEN-RPMHDR-IDX-HUGE / -SEC-PAST (the panel path of the size refusal), OPEN-Z-OK (a small
  tar compressed to `.Z` with 9-bit codes by the fixture's own LZW encoder, self-checked by a decoder),
  OPEN-Z-BITS8 (the same stream declaring 8 bits) added (analyze C1).

## After

- `.\build.cmd` -> BUILD SUCCEEDED (warnings C4267 in untar.cpp lines 2501 / 2522 / 3194 are pre-existing).
- `saltests.exe` -> `saltests: 659097 checks, 0 failed`.
- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- Probe `probe/result_after.txt`: **PASS 58, FAIL 0** (29 rows x VIEW/OPEN + END). Every crafted entry row
  prints the damaged mark and all good values; every size row shows "Corrupted file header record." (then
  the viewer's existing "not recognised as an RPM archive" box) and no hang; the four NAME0 rows show
  "Corrupted file header record." and the program keeps running; the controls (VIEW-OK / -EDGE /
  -SIG-EDGE with the I18N summary as text, the four OK archives, OPEN-Z-OK) pass; OPEN-Z-BITS8 shows the
  bad-flags box. Registry restored and identical.
- Negative control: the same probe on HEAD's build (`probe/result_before.txt`, `result_before2.txt`) failed
  every crafted row (8 crashes, 3 hangs, 5 heap dumps); the new OPEN-RPMHDR / OPEN-Z rows were added after
  that run (their before state: see the review).
- Regression probes of the area on this build: 393 `cpio393_probe.ps1` PASS 28 / FAIL 0
  (`probe/regress_393.txt`, as recorded by 393), 395 `cpiosolo_probe.ps1` PASS 46 / FAIL 0
  (`probe/regress_395.txt`, as recorded by 395).
- Translations: no UI string, menu or dialog changed (only existing strings are shown; the dump's new
  text is untranslated like all its labels) - no `.slt` refresh.

## Review

### Review 1 (refute-first, general-purpose agent)

No MUST. Re-measured: build, saltests 659,097 / 0, encoding 0, probe 58 / 0. Negative controls: main's TAR
plug-in on the rows added after the before run - OPEN-RPMHDR-IDX-HUGE ("Memory allocation error."),
OPEN-RPMHDR-SEC-PAST ("Error reading archive file:"), OPEN-Z-BITS8 ("Unexpected data in compressed
stream") and VIEW-OK (summary missing) fail; six mutants of `salrpmbounds.h` (off-by-one, 32-bit wrap,
no-NUL accepted, name size 0 accepted, I18N as fixed-size, no index limit) all caught by saltests. Real
packages (CentOS 7 basesystem / setup, Fedora 43 bash-completion) checked with the same rules in Python:
every header fits, 0 damaged entries.

- SHOULD S1 (pre-existing, severity 5 -> fixed here, rule 11): entries may overlap - 65,535 BIN entries
  each covering a 1 MB section make F3 on a 2 MB package write about 196 GB into the dump (computed by the
  reviewer, not run). Fixed: a per-header budget of section bytes printed (`SalRpmDumpBudget` = 2 x the
  section + 64 KB; well-formed entries do not overlap, so they add up to at most the section) with
  `SalRpmEntryDataBytes`; an entry past the budget prints `not shown - the entries of this header cover
  more data than the header section holds`. saltests: data-bytes brute force (guarded sections) + the
  65,535-entry case (2 shown). Probe rows VIEW-OVERLAP / VIEW-SIG-OVERLAP (4000 entries each covering
  the section) added.
- NOTE N1: `rpmbounds488_tests.inc` not clang-format clean -> clang-format applied to it and to
  `salrpmbounds.h`.
- NOTE N2: no GUI row reaches a CLEAR code or a width change in `.Z` - the memset change there is checked by
  reading only (cannot change a valid stream). Accepted.

Finding F3 on the way (severity 4, fixed): the first VIEW-OVERLAP run stopped at the debug assertion
`_ASSERTE(read > 512)` in `rpm/rpm.cpp` (`CRPM::CRPM`): when the header ends near the end of the 32 KB read
buffer, only a few payload bytes are left in it; with fewer than a gzip header the payload was not even
recognised (a real package whose header ends at the wrong place). Now the buffer is topped up from the
file (its position is right after the buffered data - all reads were sequential) before the payload
stream is created. Probe VIEW-OVERLAP / VIEW-SIG-OVERLAP: assertion -> PASS.

After review 1: build OK; saltests 659,109 / 0; encoding 0; probe `probe/result_after_review1.txt`
PASS 62 / FAIL 0.

### Review 2 (refute-first, general-purpose agent)

No MUST. Re-ran saltests 659,109 / 0, encoding 0; confirmed the payload top-up (rpm.cpp) correct in both
`CRPM` callers (file position after the buffered bytes, `StreamPos` / `InputSize` consistent; its own rows
with 0 / 5 / 11 payload bytes left in the buffer passed in the viewer and the panel); every other check
of review 1 held.

- SHOULD S2 (severity 5 -> fixed, rule 11): the review-1 budget limited what was printed, not what was
  scanned - 65,000 STRING entries over 4 MB without a NUL (a 5 MB package) each scanned the section: no
  viewer within 120 s, main window not responding. Fixed: `SalRpmCheckEntry` (replaces
  `SalRpmEntryDataBytes`) checks an entry while reading at most the header's budget and charges what it
  read (also the scan of a damaged string), so all entries of a header read at most 2 x the section +
  64 KB. saltests: the 65,535-entry cases (2 damaged then 65,533 not shown, budget 0; 2 BIN fits) and a
  brute force over every budget 0 .. 2 x size + 18 against the unbudgeted rule, guarded sections.
  Probe row VIEW-SCAN: before the fix (review-1 build) `probe/result_review2_before.txt` FAIL (hang,
  WM_NULL False) -> PASS.
- NOTE N3 (fixed): the whole-table clear on every CLEAR code made a CLEAR flood cost seconds per 100 MB;
  now a CLEAR clears the entries made since the last clear (`FreeEnt` entries - entries at or above it are
  untouched since the whole-table clear at start); the start still clears the whole table.
- NOTE N4 (two pre-existing limits): (a) the dump prints up to about 25 characters per section byte (an
  empty string of an array), so a well-formed 256 MB section of NULs still writes several GB - recorded
  as a limit, the comment of `SalRpmDumpBudget` says so; (b) severity 4, fixed: `RPMReadHeader` checked
  `DataEnd - DataStart < 8` and the magic without refilling the buffer - a main header right after a
  signature ending at the 32 KB buffer's end was "not recognised as an RPM archive"; now the 8 bytes are
  read through `FReadBlock` (refills). Probe row VIEW-SIG-BIG (signature ending exactly at 32,768): before
  FAIL (two "not recognised" boxes) -> PASS.

After review 2: build OK; saltests 659,116 / 0; encoding 0; probe `probe/result_after_review2.txt`
PASS 66 / FAIL 0.

### Review 3 (refute-first, general-purpose agent)

No MUST, no SHOULD. Re-ran saltests 659,116 / 0, encoding 0, clang-format clean; probe rows VIEW-OK /
-OVERLAP / -SCAN / -SIG-BIG / -SIG-OVERLAP, OPEN-RPMCPIO-*, OPEN-Z-* PASS 18 / 0. Own harness: 3.1 million
random entry sequences over guarded sections with every read counted - `SalRpmCheckEntry` never reads past
the section or the budget, charges exactly the bytes read, `srecFits` exactly as specified; 65,535
STRING_ARRAY entries of count 0xFFFFFFFF over 1 MB read exactly the budget; mutant `>= budget` -> `> budget`
caught (122,973 violations). The CLEAR change is equivalent for every stream (`PrefixTab` is written only
at `FreeEnt < MaxMaxCode`); the magic read through `FReadBlock` changes only the truncated case (N1).

Only severity 1-3 notes (maintainer rule 2026-12-08: recorded, not fixed further):
- N1 (accepted): a package ending within 8 bytes after the signature now reports end-of-file (viewer: the
  second box; panel: the end-of-file box instead of trying the other formats) - consistent with the other
  truncation points.
- N2 (documentation, done): the contract lists `SalRpmDumpBudget` / `SalRpmCheckEntry`; FR-005 and its
  clarification describe the CLEAR clear as done; FR-002 names the "not shown" text.
- N3 (accepted): saltests prove reads stay inside the section (guard page) and the budget never grows, but
  do not count reads; the reviewer's counting harness covered it.
- N4 (severity 2 -> Inbox `tar-the-rpm-viewer-leaks-its-header-buffers-when-the`): pre-existing leak of
  `Index` / `SectionData` when the signature padding read fails.
- N5 (harmless): in the panel `CRPM` counts positions from 0 even inside an outer offset - `bytesLeft` is
  overestimated by that offset, allocations stay capped by the file size.

Regression probes after review 2's fixes: 393 PASS 28 / 0, 395 PASS 46 / 0.
