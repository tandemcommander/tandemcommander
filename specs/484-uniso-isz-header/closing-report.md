# Closing report - 484-uniso-isz-header
Backlog item: iso-plug-in-a-crafted-isz-header-crashes-the-program-on-open - ISO plug-in: a crafted ISZ header crashes the program on open
Outcome: closed

## What changed

- `src/common/salisz.h` (new, header-only): `SalIszGeometryValid` - the ISZ header's sector size (> 0, dividing
  the chunk size), chunk size (1 .. 64 MiB), pointer width (1-4), chunk count (1 .. 2^26), the pointer table
  inside the file (64-bit) and the image ending in the last chunk, giving the table size, image size and last
  chunk size; `SalIszChunkPointer` (decodes one pointer); `SalIszChunkValid` (a zlib / bzip2 chunk stored with
  more than 128 MiB); `SalSortedBlockFind` (binary search of sorted blocks).
- `src/plugins/uniso/isz.cpp` `CISZFile::CISZFile`: the rule before any allocation; every refusal is the
  existing "This file does not appear to be a compressed ISZ image or is incomplete. It does not contain a
  valid ISZ header." box; the block table becomes `pBlocks` only when complete - every failure leaves it NULL
  and frees what it allocated once (the use after free / double free of the item is gone); the last chunk's
  size and the image size come from the rule in 64 bits.
- `src/plugins/uniso/BlockedFile.h/.cpp`: `bBlocksSorted` (set only by the ISZ reader) - `LoadBlock` then takes
  the one candidate from `SalSortedBlockFind` instead of a linear search of the whole table (review 1); DMG
  unchanged.
- `src/saltests/isz484_tests.inc` (`TestIszGeometry484`, 74 checks), called from `saltests.cpp`.
- No UI text, no translation, no plug-in interface change.

## Measurements (before / after, commands)

- Probe `specs/484-uniso-isz-header/probe/isz484_probe.ps1` (images by `isz484.py`; whole unpack with "Delete
  archive after unpacking"), run with `tools\run_on_hidden_desktop.ps1` (quickstart.md):
  - main 1b83c114 (`result_before_debug.txt`): PASS 20 / FAIL 12 - C-SECT0 (sector size 0) and C-OVERFLOW
    (width 255 x 16,843,010) ended the program with a bug report; C-WIDTH0, C-WIDTH5, C-NBLOCKS0, C-BIGBLOCK,
    C-NOTDIV, C-MORE, C-FEWER, C-BIGCHUNK opened (garbage reads, block errors, a 1 GiB allocation, C-WIDTH5
    even unpacked and deleted); valid images unpacked.
  - after (`result_review1_debug.txt`): PASS 34 / FAIL 0 - 6 valid images unpack whole, 11 crafted ones show
    only the no-header box, are kept, no memory box, the program keeps running.
  - V-MANY (2^24 one-sector chunks, 2 MiB at the end): 48.5 s with the linear lookup -> 8.3 s.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict`: TOTAL: 0 finding(s).
- `.\build.cmd`: BUILD SUCCEEDED (no warning in the changed files).
- saltests: 658,591 checks, 0 failed (main 658,517).
- Mutants (`probe/mutants484_fast.py`, the tests compiled alone under %TEMP%): 20 of 23 caught; the 3 survivors
  (chunk size 0, count 0, image 0) are equivalent - the image-against-chunks check refuses them on its own.
- Feature 475's DMG probe (shared `LoadBlock`): PASS 40 / FAIL 0.

## Reviews (findings and what was done)

- Review 1: no MUST. SHOULD clang-format - fixed; SHOULD person check not recorded - added to the release
  checklist; NOTE linear block lookup (severity 3) - fixed with a binary search for ISZ; NOTE memory of 2^26
  chunks - recorded as a limit.
- Review 2: no MUST, no SHOULD (differential tests of the rule and of the new lookup against main's code). NOTE
  decompression-bomb class - not a defect of this reader, recorded in the fix-log.

## Owed to a person (the lines added to the release checklist)

- `manual-checks-owed-before-the-next-release`: open real UltraISO ISZ images (zlib, bzip2, a large one) - Enter
  lists, F5 / Alt+F9 extract byte-identical, no "not a compressed ISZ image" box (feature 484).
- The CHANGELOG entry below (no `## [Unreleased]` section in `CHANGELOG.md`; the tree is prepared for 0.6.0).

CHANGELOG entry for the next release:

```text
- **Opening a crafted ISZ image ended the program** (feature 484).
  - **Before:** an `.isz` file (or any file starting with `IsZ!`) whose header claimed a sector size of 0, a
    pointer table larger than 4 GiB, or a chunk-pointer width of 0 or more than 4 ended Tandem Commander with an
    error report or read memory outside the image's tables when it was opened in the ISO plug-in; other
    impossible headers opened and failed later with series of error boxes.
  - **Now:** such a header is refused when the image is opened with "This file does not appear to be a
    compressed ISZ image or is incomplete. It does not contain a valid ISZ header."; the image is kept, also
    by "Delete archive after unpacking". Large ISZ images with many chunks unpack faster. Limit: a header whose
    sector count does not end in its last chunk is refused, also when an older version opened it.
```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- The ISZ block lookup was linear in the chunk count (review 1, severity 3): binary search, saltests, probe row
  V-MANY 48.5 s -> 8.3 s.
- A check of the run's own saltests was wrong (pointer type bits) - found by the mutants, fixed before review.

## New Inbox items (slug - title)

- none
