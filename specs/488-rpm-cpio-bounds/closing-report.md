# Closing report - 488-rpm-cpio-bounds
Backlog item: tar-a-crafted-rpm-or-an-empty-cpio-name-reads-out-of-bounds - TAR: a crafted .rpm (F3) or an empty cpio name reads out of bounds
Outcome: closed

## What changed

- New header-only rules `src/common/salrpmbounds.h`: `SalRpmHeaderSizesFit` (rpm's own limits 0xFFFF
  entries / 0x0FFFFFFF bytes, and index + section no larger than the rest of the file),
  `SalRpmElementSize`, `SalRpmEntryFits`, `SalRpmDumpBudget`, `SalRpmCheckEntry` (an entry checked
  against the section while reading at most the header's budget), `SalCpioNameSizeValid` (1..10000).
- `src/plugins/tar/rpm/rpmview.cpp`: `RPMReadHeader` refuses a header beyond the limits or larger than the
  file before allocating ("Corrupted file header record."), reads the magic through `FReadBlock`;
  `PrintIndexEntry` prints `damaged entry - its data lies outside the header section` or `not shown - the
  entries of this header cover more data than the header section holds`; I18N strings printed as text;
  no second box after a failed signature.
- `src/plugins/tar/rpm/rpm.cpp`: the 32 KB buffer is topped up after the header (the debug assertion
  `read > 512` removed).
- `src/plugins/tar/untar.cpp` `ReadCpioName`: a name size of 0 refused; the name copied by its length.
- `src/plugins/tar/compress/uncompress.cpp`: the whole prefix table cleared at start, the used part on a
  CLEAR code; fewer than 9 bits per code refused.
- `saltests`: `TestRpmBounds488` (boundaries, wraps, brute force over sections placed before a
  `PAGE_NOACCESS` page, the 65,535-entry cases, cpio name sizes).

## Measurements (before / after, commands)

`specs/488-rpm-cpio-bounds/probe/rpm488_probe.ps1` (fixtures `mkrpm488.py`, hidden desktop, Debug x64):

- Before, at 5c88c416: `result_before.txt` PASS 18 / FAIL 32, `result_before2.txt` PASS 4 / FAIL 4 -
  8 access violations (4 F3, 4 cpio / rpm opens with name size 0), 3 hangs (index count 0xFFFFFFFF,
  section size 0xFFFFFFF0, signature index count), heap bytes in 5 dumps; the I18N summary as one hex byte.
- After: `result_after_review2.txt` PASS 66 / FAIL 0; registry restored and identical.
- Rows added during the reviews failed on the earlier builds: VIEW-SCAN (hang) and VIEW-SIG-BIG
  (`result_review2_before.txt`); OPEN-RPMHDR-*, OPEN-Z-BITS8 and VIEW-OK on main's plug-in (review 1).

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- `.\build.cmd` -> BUILD SUCCEEDED (C4267 warnings in `untar.cpp` are pre-existing).
- `saltests.exe` -> `saltests: 659116 checks, 0 failed`.
- Probe 488: PASS 66 / FAIL 0. Regression probes of the area: 393 `cpio393_probe.ps1` PASS 28 / 0,
  395 `cpiosolo_probe.ps1` PASS 46 / 0.
- No UI string changed - no `.slt` refresh.

## Reviews (findings and what was done)

- Review 1: no MUST. SHOULD S1 (overlapping entries -> a dump of about 196 GB from a 2 MB package):
  fixed with a per-header budget. NOTE N1 clang-format applied; N2 accepted.
- Review 2: no MUST. SHOULD S2 (the budget limited printing but not scanning -> a hang): fixed with
  `SalRpmCheckEntry`. NOTE N3 (CLEAR flood cost) fixed; N4a (dump size limit) recorded, N4b (magic peek
  without a refill) fixed.
- Review 3: no MUST, no SHOULD; NOTEs of severity 1-3 only - N2 documentation fixed, N4 to the Inbox,
  N1 / N3 / N5 accepted (maintainer rule 2026-12-08).

Details: `fix-log.md`, section *Review*.

## Owed to a person (the lines added to the release checklist)

- None for the release checklist: every probe row was driven.
- `CHANGELOG.md` has no `## [Unreleased]` section (the top one is `[0.6.0] — 2026-12-12`), so the run did
  not create one. The entry to add:

```text
- **Viewing (F3) a crafted `.rpm` package could crash or hang the program or show bytes of its memory,
  and opening a crafted `.cpio` or `.rpm` archive could crash it** (feature 488).
  - **Before:** the RPM viewer trusted the sizes and offsets of the package header: a damaged header
    crashed the program, made it stop responding, or put unrelated program memory into the view; a cpio
    member stored with an empty name crashed the program when the archive was opened.
  - **Now:** a header larger than the package or than rpm itself allows is reported as damaged
    ("Corrupted file header record."), an entry whose data lies outside its header is shown as damaged,
    and an archive member with an empty name is refused. The package summary is shown as text. A `.Z`
    file declaring fewer than 9 bits per code is refused.
  - **Limits:** the viewer of a very large well-formed header still writes a large temporary listing.
```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- F1 (2): an I18N string (the package summary) printed as one hex byte - now text.
- F2 (2): a second "Error reading archive file" box after a failed signature header - dropped.
- F3 (4): a header ending near the end of the 32 KB read buffer left too few payload bytes (debug
  assertion; payload not recognised) - the buffer is topped up.
- Review S1 (5), S2 (5), N3, N4b (4) - see *Reviews*.

## New Inbox items (slug - title)

- `tar-the-rpm-viewer-leaks-its-header-buffers-when-the` - TAR: the RPM viewer leaks its header buffers
  when the signature padding is cut off
