# Closing report - 485-pictview-libexif-update
Backlog item: pictview-exif-library-is-libexif-0-6-20-without-later-fixes - PictView's Exif library is libexif 0.6.20 or older, without fixes since 2012
Outcome: closed

## What changed

- `src/plugins/pictview/exif/libexif/`: upstream libexif 0.6.26 (tag `v0.6.26`, commit
  b2edc5a8adf4d1b79ce9413a9c9d8f3ab871c082, 2026-04-14) instead of 0.6.20 + a few 2010-11 commits.
  Commit bb40cdd1 is the pure upstream tree; e1f804e2 adds the three local patches listed in
  `libexif/VENDORED.md` (TranslateText in `i18n.h`, the 142 wide loader in `exif-loader.c/.h`,
  `<crtdbg.h>` in `exif-mem.c`). Apple maker note not vendored (disabled upstream).
- `exif/config.h`: the MSVC conversion warnings of the upstream files silenced in one place; the two
  libjpeg files with Tandem Commander code restore them.
- `exif.vcxproj` / `.filters`: new upstream files. `EXIF_DLL_VERSION` 9, `VERSION 9.0`; exports
  identical (ordinals 1-8).
- `exif.c` + new pure rule `src/common/salexifnoteid.h`: the stored Exif highlight numbers of Canon
  maker-note values stay what 0.6.20 gave them; values only the new library lists get numbers of
  their own (below 2^31). `saltests` `TestExifNoteId485`.
- `doc/third_party.txt`: libexif version 0.6.26, copyright holders of the new files.

## Measurements (before / after, commands)

- ASan harness (`probe/build_harness.ps1`, `probe/run_crafted.ps1`, inputs `probe/make_cve_inputs.py`):
  PASS 4 / CRASH 6 (stack-buffer-overflow write `exif-entry.c:562`, heap over-read
  `exif-utils.c:225`, divide by zero `mnote-olympus-entry.c:571`) -> PASS 10 / CRASH 0.
- Mutation fuzzing (`probe/run_fuzz.ps1`, 91 real photos of ianare/exif-samples + control): seeds 1-4
  crash at iterations 1033 / 260 / 14 / 123 -> 4 x 250,000 mutants without a crash.
- 132 guard: pristine 0.6.20 access violation on an IFD offset near 4 GB; pristine 0.6.26 and the
  tree ok.
- Listing comparison (`probe/compare_listings.py`): 3,566 of 3,613 old entries identical; TITLE 4,
  LOST 5, VALUE 38, NEW 178 - each explained in `fix-log.md` section 3 (old numbering rule on the
  new library: TITLE 88, LOST 12).
- GUI (`probe/pv485_probe.ps1`, hidden desktop): the 0.6.0 release's EXIF.DLL PASS 4, FAIL 4
  (exit 0xC0000409; divide-by-zero bug report) -> the tree PASS 8, FAIL 0.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict`: TOTAL: 0 finding(s).
- `python tools/check_third_party_notices.py`: OK.
- `build.cmd` (Debug x64): BUILD SUCCEEDED, no warning of the exif project.
- `saltests.exe`: 658,900 checks, 0 failed (negative controls: `counted = titled;` -> 8 failures;
  the 0x80000000 range -> 13 failures).
- Probes: pv485 8 / 0; 132's `thumb132_probe.ps1 -UniRoot` 20 / 0 / NOT DRIVEN 0; 132's
  `exifdll_measure.py` identical to 132's result; 267's `pv267_probe.ps1` 80 / 0. Registry restored
  identical in every GUI run.

## Reviews (findings and what was done)

- Review 1: MUST - new-only highlight numbers (0x80000000 range) were lost after a restart because
  PictView reads them with `_ttoi` -> range 0x40000000-0x5FFFFFFF, saltests round trip. NOTE 4
  (warnings silenced for libjpeg) fixed. NOTE 2 / 3 (crafted Canon edge cases) -> Inbox. NOTE 5
  documented.
- Review 2: no MUST. SHOULD - the libjpeg warning restore stood before `i18n.h`, which includes
  `config.h` again -> moved, verified with `cl /W3`. NOTE 2 (crafted Canon edge case) -> the same
  Inbox item. NOTE 3 (closing records) -> this step.

## Owed to a person (the lines added to the release checklist)

- 1 check added to `manual-checks-owed-before-the-next-release`: Exif highlights on a real Canon
  photo survive a restart (an old entry and a new-only one), and a 0.6.0 highlight still marks the
  same entry.
- The CHANGELOG entry below (no `## [Unreleased]` section in `CHANGELOG.md`; the tree is prepared
  for 0.6.0).

CHANGELOG entry for the next release:

```text
- **A crafted photo could crash the program from PictView's Exif window**
  (feature 485). PictView read Exif data with a 2010 copy of libexif (0.6.20) that lacked every
  security fix since 2012: an Exif block with too many values, an unterminated Windows title or a
  Nikon lens record with zero denominators overflowed a buffer or divided by zero inside the
  program. PictView now uses libexif 0.6.26 (2026). Highlighted Exif entries stay highlighted.
  A few entries read differently: Gamma in the main image's block is no longer listed, Canon
  entries stored with an invalid format are skipped, and some titles and values follow the new
  library (F-Number, Exif version 2.32).
```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- The stored Exif highlight numbers moved to other entries with the new library (severity 5):
  `salexifnoteid.h`, saltests, listing comparison TITLE 88 -> 4 (the 4 are upstream title changes).
- `build_harness.ps1` failed with a relative `-ExifDir` (now resolved to absolute paths).

## New Inbox items (slug - title)

- `pictview-exif-highlights-crafted-canon-maker-notes-can-give` - PictView Exif highlights: crafted
  Canon maker notes can give two entries one number
