# Fix log - 484-uniso-isz-header

Backlog item `iso-plug-in-a-crafted-isz-header-crashes-the-program-on-open` (severity 7, source
analysis:2026_12_13 - Codex SEC-07, Antigravity TC-SEC-016). No maintainer decisions.

## Measurement before (main 1b83c114, Debug x64)

Sites found by name at HEAD: `src/plugins/uniso/isz.cpp` `CISZFile::CISZFile` (the item's Evidence holds:
`nBlocks = header.nblocks`, `size = nBlocks * header.ptr_len` in a DWORD, `pCurChunk[header.ptr_len - 1]`,
`header.block_size / header.sect_size`, `free(pBlocks)` without NULL on the pointer-table allocation failure;
`IsOK()` / `~CBlockedFile` in `BlockedFile.cpp`). Reachable: `CISOImage::Open` (`isoimage.cpp`) builds a
`CISZFile` for any file with `IsZ!` at offset 0 (no DMG footer); `.isz` is a default extension of the
plug-in (on by default).

Probe `probe/isz484_probe.ps1` (built on 475's DMG probe), images by `probe/isz484.py` (written from
scratch: an inner ISO 9660 image, TOP.TXT and BIG.TXT, in 32 KiB chunks). Each row unpacks the whole image
(Alt+F9) with "Delete archive after unpacking".

```text
powershell -File tools\run_on_hidden_desktop.ps1 -Log ...\run_before2.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File ...\isz484_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label before -OutFile ...\result_before.txt -Lib specs\098-long-path-overruns\probe\fix_probe_lib.ps1"
```

`probe/result_before_debug.txt`: PASS 20, FAIL 12 (16 RUN rows + 16 END rows):

| Row | main |
|---|---|
| V-ZLIB V-BZIP2 V-COPY V-WIDTH4 V-SECT512 | PASS - unpacked whole, no window |
| C-SECT0 (sector size 0) | **FAIL - the program ended (fatal window, bug report saved)** |
| C-OVERFLOW (width 255 x 16,843,010) | **FAIL - the program ended (bug report)** |
| C-WIDTH0 | FAIL - opened; "Cannot read data ... at position 57" boxes, "Unknown file format" |
| C-WIDTH5 | FAIL - opened and unpacked (a 32-bit shift, undefined behaviour), image deleted |
| C-NBLOCKS0 | FAIL - opened as an empty image, 17 boxes |
| C-TABLEPAST | PASS - already refused with the no-header box (the table read comes short) |
| C-BIGBLOCK C-NOTDIV | FAIL - opened, block / "data block" errors |
| C-MORE C-FEWER | FAIL - opened, zlib block errors |
| C-BIGCHUNK | FAIL - (first run: the generator set the size of the ZERO chunk - unpacked; generator fixed to the first zlib chunk, re-run alone in `result_before_bigchunk_debug.txt`: opened, a 1 GiB allocation, read-error boxes) |

Generator trap: the first version padded the last chunk to 32 KiB; main then refused even the valid
zlib / bzip2 images ("Unpacking a ZLIB-compressed block failed") - the reader inflates the last chunk into
its shorter size and needs the stream to end exactly there. Real writers store the last chunk short; the
generator does so now (the first run's result is not kept).

`BL verify` at 1b83c114: reproduced.

## Analyze

One run: 0 CRITICAL, 0 HIGH. LOW U1 (2352-byte sectors in the saltests) and I1 (SC-001 count "8 more") fixed.
MEDIUM C1 accepted: the pointer-table allocation failure (FR-004) cannot be driven - with the new caps the
table is never larger than the file - so it is checked by reading and by the review.

## Implementation

- T002 `src/common/salisz.h` (new, header-only): `SalIszGeometryValid` (sector size > 0 and dividing the
  chunk size; chunk size 1 .. 64 MiB; width 1 .. 4; count 1 .. 2^26; the table inside the file in 64 bits;
  (count - 1) x chunk < image <= count x chunk; gives the table size, image size and last chunk size),
  `SalIszChunkPointer` (decodes widths 1-4, refuses others without reading), `SalIszChunkValid` (a zlib /
  bzip2 chunk stored with more than 128 MiB).
- T003/T004 `src/saltests/isz484_tests.inc` (`TestIszGeometry484`), included and called by `saltests.cpp`.
- T005/T006 `src/plugins/uniso/isz.cpp` `CISZFile::CISZFile`: the file size (`GetFileSizeEx`) and the rule
  before any allocation; the pointer table first, then the block table in a local pointer that becomes
  `pBlocks` / `nBlocks` only when complete - every failure leaves `pBlocks` NULL and frees what it
  allocated once (before: the table was freed and kept on the pointer-table allocation failure); every
  pointer through `SalIszChunkPointer` / `SalIszChunkValid`; the last chunk's size and the image size from
  the rule (the 32-bit `size` arithmetic of the trim is gone).

## Measurement after (Debug x64, branch)

- `.\build.cmd` -> `BUILD SUCCEEDED`, no warning in `isz.cpp` (rebuilt alone).
- saltests: `saltests: 658576 checks, 0 failed` (main 658,517; the 59 checks of `TestIszGeometry484`).
  Trap: the first run after the change printed 658,517 / 0 - a saltests run still held the old exe open while
  the build linked (`LNK1168` when repeated), so the old binary ran; the check count is the proof the new
  tests ran. One check of mine was wrong (pointer byte 0xBF has the type bits 10 = zlib, not bzip2; now
  0xFF) - found by the mutant run, fixed.
- Probe `probe/result_after_debug.txt`: **PASS 32, FAIL 0** - the 5 valid images unpack whole and are
  deleted; all 11 crafted images show only "This file does not appear to be a compressed ISZ image or is
  incomplete. It does not contain a valid ISZ header.", no memory box, the image kept, the program running;
  registry restored and identical.

## Mutants (T009)

`probe/mutants484.ps1` (475's method: mutate the header in place, rebuild saltests) needs minutes per
mutant; its first run was stopped at the 10-minute limit and left one mutant in `salisz.h` - restored by
hand (line 57, checked against the committed text) before anything else. Batch 1 (4 mutants, in place) gave:
chunk size 0 / cap / divisibility 1 / 3 / 2 failures - the 1 was the wrong check above. Then
`probe/mutants484_fast.py` + `probe/mutants484_driver.cpp`: the same tests compiled alone by `cl` with a
mutated copy of the committed header in a folder under %TEMP% (the repository is never written).
`probe/saltests_mutants.txt`: unmutated 59 / 0; **17 of 20 mutants caught** (sector size 0 and pointer width 0:
the driver crashes - 0xC0000094 divide by zero, 0xC0000005 access violation - exactly the item's defects;
the others 1-18 failed checks). Three survive and are equivalent: "chunk size 0", "count 0" and "image 0"
make count x chunk or the image 0, which the image-against-chunks check refuses on its own; the explicit
checks stay (they document the rule and keep the arithmetic away from 0).

## Review

### Review 1 (independent agent, refute-first) - no MUST

- Checked: the rule against an independent reference with unbounded integers (3,000,000 cases, outputs equal);
  the mutant harness re-run (17 of 20, the 3 survivors equivalent); `isz.cpp` by reading (checks before any
  allocation, every failure path frees once and leaves `pBlocks` NULL, the last-chunk size equals main's trim
  for every accepted geometry); the only caller `CISOImage::Open`; the before/after probe results; encoding.
- SHOULD 1 - the new sources were not clang-formatted (comment alignment in `salisz.h`, `isz.cpp`,
  `isz484_tests.inc`): **fixed** (clang-format 17 on the changed files; an unrelated line it reformatted in
  `BlockedFile.h` was put back).
- SHOULD 2 - the check with a real ISZ image owed to a person was not recorded: it is task T011, a line of
  the release checklist at closing (done in step 8).
- NOTE 1 - severity about 3, inside rule 11: **fixed** (see *Findings fixed on the way*). The memory part
  (2^26 chunks of width 1 - a 64 MiB file - still make a 2.5 GiB block table) is not changed: main allocated the
  same; an allocation the core's memory box answers. Recorded as a limit.
- NOTE 2 - the reviewer did not run saltests; NOTE 3 - closing records not yet written (step 8).

### Review 2 (independent agent, refute-first, HEAD 0215d435) - no MUST, no SHOULD

- Checked: the stored probe results against the build time of `uniso.spl` (linked after the last source change,
  before the probe run); the mutant harness (74 / 0, 20 of 23 caught, survivors equivalent); a differential test
  of 20,000 random geometries against main's trim arithmetic and about 1.33 million lookups of `LoadBlock`'s new
  selection against main's linear search (ISZ edges, unsorted overlapping DMG-like tables with the flag off, 2^26
  blocks; a mutant `outPos < pos` gave 335,209 mismatches - the test catches a wrong search); the caller; data
  loss (a refused image is kept); encoding and clang-format.
- NOTE 1 - the 2.7 GB block table for 2^26 chunks of width 1: the recorded limit (an allocation the core's memory
  box answers on a small machine, never a crash).
- NOTE 2 - an image of zero chunks may claim files of up to 2^52 bytes (a decompression bomb): not a defect of
  this reader - every unpacker of the program (ZIP, 7-Zip, TAR) writes what an archive declares, the copy
  progress can be cancelled and a full disk is reported; recorded here, no item.
- NOTE 3 - closing records and the person check: done in step 8. NOTE 4 - saltests not run by the reviewer (the
  run's own run: 658,591 / 0).

## Findings fixed on the way

- **The block lookup was linear in the chunk count** (review 1 NOTE 1, severity 3): `CBlockedFile::LoadBlock`
  searched the whole block table for every chunk it loaded. Measured with the new probe row V-MANY (a valid
  image of 2^24 one-sector chunks, FAR.TXT of 2 MiB at its end; `probe/result_many_before_debug.txt`): **48.5 s**
  to unpack (the row still within its 90 s). Now the ISZ reader marks its blocks sorted (`bBlocksSorted`, set
  only by `CISZFile` - its chunks follow each other from 0 without a gap) and `LoadBlock` takes the one
  candidate from `SalSortedBlockFind` (salisz.h, binary search; saltests incl. a comparison with the linear
  search over 100,001 blocks; 3 search mutants caught); the DMG reader keeps the linear search (its blocks are
  not known to be sorted). After (`probe/result_review1_debug.txt`): **8.3 s** for the row, program start and
  generation included.

## Checks after review 1

- `.\build.cmd` -> `BUILD SUCCEEDED`; saltests `658591 checks, 0 failed` (main 658,517 + 74 of
  `TestIszGeometry484`).
- `probe/saltests_mutants.txt` (fast harness, the working tree's header): unmutated 74 / 0; 20 of 23 mutants
  caught (the 3 equivalent survivors as above).
- Probe `probe/result_review1_debug.txt`: **PASS 34, FAIL 0** (17 rows: 6 valid, 11 crafted).
- Feature 475's DMG probe (`LoadBlock` is shared): `probe/regress_475_debug.txt` **PASS 40, FAIL 0**.

## Closing

- Release checklist `manual-checks-owed-before-the-next-release`: one line added (real UltraISO ISZ images, feature 484).
- No UI string changed: no translation refresh. No `## [Unreleased]` section in `CHANGELOG.md` (the tree is
  prepared for 0.6.0): the entry is in `closing-report.md`, owed to the maintainer as in 481-483.
