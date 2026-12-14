# Closing report - 475-uniso-dmg-adc-bounds
Backlog item: iso-plug-in-a-crafted-dmg-writes-past-the-adc-decoder-buffer - ISO plug-in: a crafted DMG image writes past the ADC decoder's buffer
Outcome: closed

## What changed

- The ADC (Apple Data Compression) decoder of the ISO plug-in's DMG reader checks every token against the
  input and the output before it copies: a literal or back reference that would write past the block, a
  back reference before the block's start, a truncated token, a block that ends short, and input left over
  after the block is complete are all refused (`SalAdcDecode`, header-only `src/common/saldmg.h`). A refused
  block shows "Unpacking an ADC-compressed block failed. The disk image seems corrupted." (new string
  `IDS_ERR_BF_ADC` 1081, translated into the 8 enabled languages, pinned to the module's wording of the
  zlib / bzip2 messages).
- Opening a DMG checks the property list's range against the file before allocating it
  (`SalDmgPlistRange`, at most 128 MiB), terminates it inside the buffer (it was terminated with -1, so every
  search ran past it), skips a `mish` record shorter than its header (`SalDmgMishBlockCount`), grows the
  block list without losing it on a failed `realloc`, and validates every block entry (`SalDmgBlockValid`:
  sector limits, the image's end, compressed blocks <= 64 MiB output / 1..128 MiB input, the input inside
  the file, a COPY block's output inside the file). A bad table shows the existing property-list box once;
  an image with no block is refused.
- A block that cannot be read (ADC, zlib, bzip2, a gap in the block table, a short COPY read) marks the
  listing incomplete (feature 328's mark), so a whole unpack fails and "Delete archive after unpacking"
  keeps the image; the readable files are still extracted.
- `CCopyBlock::Read` passes the position its read-error message expects, and reports a short read.

## Measurements (before / after, commands)

- Probe `specs/475-uniso-dmg-adc-bounds/probe/dmg475_probe.ps1` (images written by `probe/img475.py`) on
  the hidden desktop (`tools\run_on_hidden_desktop.ps1`), Debug x64:
  - main 9639564f: **19 PASS / 15 FAIL** - HEAP CORRUPTION at `dmg.cpp` (A-OVER, A-REF, the item's own
    trailing-input block), silent unpacks that deleted the image (A-BACK, A-TRUNC, A-SHORT, A-TRUNC3),
    memory boxes (P-PAST, B-SHORTMISH), 49 windows (B-HUGE), no message (P-NODATA);
  - the feature: **40 PASS / 0 FAIL** (20 rows, `probe/result_review1_debug.txt`; 36 / 0 before review 1
    added B-GAP and B-COPYPAST);
  - negative control (this build with main's `uniso.spl`): **22 PASS / 18 FAIL**
    (`probe/result_negctl_review1.txt`).
- Feature 403's probe (regression): 16 / 0.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`
- `.\build.cmd` and `.\build.cmd full` -> `BUILD SUCCEEDED`
- saltests -> `658123 checks, 0 failed` (`TestDmgAdc475`, 89 checks, decoder inside guard zones)
- 11 mutants of the rules (`probe/mutants475.ps1`): every one fails saltests
- translations: 1 gap x 8 languages, 584 DeepL characters, 0 validation failures, 8 pins;
  `translate.slt --verify` round-trip byte-exact (306 files)
- probe 40 / 0 (main 19 / 15; main's plug-in on this build 22 / 18); feature 403's probe 16 / 0

## Reviews (findings and what was done)

- Review 1 (refute-first agent): no MUST. SHOULD 1 (a gap in the block table or an unreadable COPY block
  still let the image be deleted) and SHOULD 2 (a COPY block's range checked by its input size) fixed, with
  probe rows B-GAP / B-COPYPAST and 4 saltests cases; NOTEs recorded in `fix-log.md` (strict trailing
  input kept as the spec's clarification, the plist cap and the cache limit, mutants for the sector and
  image limits added).
- Review 2 (refute-first agent): no MUST, no SHOULD; re-ran the probe and saltests, a mutant without the
  listing mark (the image is then deleted), 400,000 random ADC streams and 200,000 fuzzed property lists
  under AddressSanitizer (no fault). NOTE 1 (`UnBase64` was not a memory-safety defect) recorded; NOTE 2
  (the shared probe library under PowerShell 7) -> Inbox; NOTE 3 (no ISZ probe row; ISZ is its own item)
  recorded.

## Owed to a person (the lines added to the release checklist)

- 1 check added to `manual-checks-owed-before-the-next-release`: real Apple DMG images with ADC (UDCO),
  zlib (UDZO) and bzip2 (UDBZ) compression list and unpack whole, byte-identical, without an error box.
- Add the CHANGELOG entry below to the next release's section (the tree has no `## [Unreleased]` section).

### CHANGELOG entry (for the next release's section)

```text
- **A crafted DMG disk image could crash the program or corrupt its memory** (feature 475).
  - **Before:** opening or unpacking a specially made `.dmg` image in the ISO plug-in could write past a buffer of the ADC decompressor - the program crashed or went on with corrupted memory; a damaged block was unpacked silently with garbage in the file, and *Delete archive after unpacking* then deleted the image. A broken block table showed an out-of-memory box or dozens of windows.
  - **Now:** every compressed block and the image's block table are checked before anything is copied or allocated. A damaged ADC block shows "Unpacking an ADC-compressed block failed. The disk image seems corrupted.", a broken table one message about the property list; when any block cannot be read, the whole unpack fails and the image is kept, while the readable files are still extracted. Valid images open as before (checked with images made in the format the plug-in reads; real images from macOS are still to be checked).
```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- A damaged block outside every file let a whole unpack succeed and delete the image (severity 5): the
  damaged-block mark -> listing incomplete; probe row A-FILE.
- `CCopyBlock::Read` showed its read error without the position its text expects (severity 2): fixed, and
  a short read now reports itself.
- The plist range check missed one order case in saltests (a surviving mutant): case added.

## New Inbox items (slug - title)

- `probe-library-fails-to-verify-the-registry-restore-when` - Probe library fails to verify the registry
  restore when started from PowerShell 7 (review:475, severity 3)
