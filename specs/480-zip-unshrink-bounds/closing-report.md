# Closing report - 480-zip-unshrink-bounds
Backlog item: zip-a-crafted-shrink-member-writes-outside-decoder-buffers - ZIP: a crafted Shrink (method 1) member writes outside the decoder's buffers
Outcome: closed

## What changed

- `src/common/salunshrink.h` (new): `SalUnshrink`, the bounded Shrink (LZW) decoder - Info-ZIP 5.20's
  algorithm with `int` codes and five refusals (code size above 13, code out of the table, chain longer
  than the stack, chain through a cleared node / KwKwK of the escape code, no free slot for a new code).
  Valid streams decode exactly as before.
- `src/plugins/zip/unshrink.cpp`: `Unshrink()` is an adapter over `SalUnshrink` (tables in the slide
  window); returns 3 for refused data.
- `src/plugins/zip/extract.cpp` `UnShrinkFile`: result 3 shows the existing *Error in compressed data* box
  (Skip / Skip all / Cancel); the partial file is deleted as for every data error.
- `src/saltests/unshrink480_tests.inc`, `unshrink480_encoder.inc`, `saltests.cpp`: 55 checks.
- No UI string, resource, plug-in list or public claim changed.

## Measurements (before / after, commands)

- Before (main 03259f55, `probe/before/harness.cpp`, old `unshrink.cpp` verbatim between guard zones):
  code size 16 accepted (read before the window), self-loop wrote 256 KiB below the window and crashed,
  orphan gave garbage, full dictionary hung, a planted full case wrote 4 KiB before the window.
- GUI probe `probe/zip480_probe.ps1` (hidden desktop, registry restored identical): main's `zip.spl`
  8 PASS / 10 FAIL (SELFLOOP-UNP / -COPY and MIXED-UNP crash 0xC0000005, LOOP2 and FULL hang, CODESIZE /
  ORPHAN garbage + CRC error) -> this branch 18 PASS / 0 FAIL.
- `7z t` (`probe/result_7z.txt`): the valid archive OK; the crafted ones Data Error, except the full
  dictionary, which 7-Zip accepts and we refuse (the item's choice; see the fix-log).
- Timing (`probe/timing480.cpp`, FR-010 <= 1.5x): new/old 0.87, 0.86, 1.02.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict`: TOTAL: 0 finding(s).
- `.\build.cmd` Debug x64: BUILD SUCCEEDED (also after the review fix).
- `saltests`: 658,330 checks, 0 failed (`TestUnshrink480` campaign: 4463 accepted, 5537 refused, 0 guard
  hits, 0 mismatches).
- Mutants of the decoder: 10 / 10 caught (`probe/result_mutants.txt`).
- Probe: 18 / 0 after, 8 / 10 before.
- Mutation pass over Explode / Reduce / Inflate (`probe/mutate480/`, `probe/result_mutate.txt`): Explode
  over-reads its input buffer at the end of the data (51 of 300 cases); with that bypassed, 20,000 cases per
  decoder clean.

## Reviews (findings and what was done)

Round 1: no MUST. SHOULD - a doubled UTF-8 BOM in `unshrink.cpp` - fixed. NOTES: full dictionary refused
vs 7-Zip (as decided; release check covers real archives); `static_assert` with a literal 64 KiB (kept,
severity 0); CHANGELOG / history owed at closing (done / see below). The reviewer's own orphan-making
encoder and a 100,000-stream ASan fuzz agreed with the old decoder on every accepted stream.

## Owed to a person (the lines added to the release checklist)

- `manual-checks-owed-before-the-next-release`: extract real PKZIP 1.x Shrink archives - byte-identical to
  `7z x`, a damaged copy gives one data-error box, no crash or hang.
- The CHANGELOG has no `## [Unreleased]` section (the tree is prepared for 0.6.0); add this entry under
  the next release's heading:

  - **A crafted old ZIP archive could crash or hang Tandem Commander** (feature 480). Members compressed
    with the PKZIP 1.x *Shrink* method were decoded without bounds checks: a crafted member could write
    outside the decoder's memory, crash the program or make unpacking run for ever. Such a member is now
    refused with the usual *Error in compressed data* message (Skip continues with the other files);
    valid Shrink archives extract as before. A Shrink stream whose dictionary fills up without being
    cleared is refused although 7-Zip accepts it; PKZIP does not write such streams.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- The missing `break` at the end of `case 2` in `UnShrinkFile` (no behaviour change - it was the last case).
- Review SHOULD: the doubled BOM in `unshrink.cpp`.

## New Inbox items (slug - title)

- zip-a-crafted-implode-member-makes-the-decoder-read-past-its - ZIP: a crafted Implode member makes the
  decoder read past its input buffer (severity 7, source measure:480)
