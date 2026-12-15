# Closing report - 490-zip-implode-input-end
Backlog item: zip-a-crafted-implode-member-makes-the-decoder-read-past-its - ZIP: a crafted Implode member makes the decoder read past its input buffer
Outcome: closed

## What changed

- `src/plugins/zip/inflate.h` / `inflate.cpp`: `InputAtEnd(decompress, error)` - sets the error and points
  the input at `INPUT_END_PAD` (4) read-only zero bytes.
- `src/plugins/zip/extract.cpp` `Refill`: end of data, read error, MAC read error and MAC mismatch call
  `InputAtEnd` (a successful read still sets `Error = 0`); `VerifyRefill`: `InputAtEnd(IDS_EOF)`;
  `ExplodeFile`: return 4 without an input error (a tree description `get_tree` refused) goes to the
  data-error box instead of a silent cancel (review 1).
- `src/plugins/zip/common.cpp` `InflateBufferRefill`: `InputAtEnd(1)`.
- `src/plugins/zip/explode.cpp` `NEEDBITS`: stops at `IDS_EOF` once the look-ahead used the zero block up.

## Measurements (before / after, commands)

- ASan harness `python specs/490-zip-implode-input-end/probe/mutate490/mutate490.py <root> <work> <vcvars64.bat> 300 [--old]`
  (before = `--old` against a worktree of 7ec78f9c): explode 51 findings -> 0; valid Implode family
  (7 members confirmed by `7z t`) 1 finding (the 16 KiB-boundary member) -> 0, all identical; Deflate /
  Deflate64 cut at 16 KiB 3 -> 0; unreduce / inflate result files identical before and after. 2,000 per
  family after: 0. Results: `probe/result_harness_before.txt`, `_after.txt`, `_after_2000.txt`,
  `_negative.txt`.
- GUI probe `zip490_probe.ps1` (hidden desktop): before PASS 4 / FAIL 6 (SHORT-UNP, SHORT-COPY,
  MIXED-UNP: access violation, garbage file) -> after PASS 12 / FAIL 0 (BADTREE-UNP added by review 1:
  before FAIL - no box, `result_badtree_before.txt`).

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- `build.cmd` -> BUILD SUCCEEDED (Debug x64).
- saltests: not run - no change in the core or `src/common/`.
- Probe 12 / 0; harness 0 findings (300 and 2,000 per family); negative control: the zero block without the
  Explode check decodes 62,398,051 bytes of zeros in 96 cases (the check is needed); review 1's controls:
  the check without the zero block leaves the 51 over-reads, a 1-byte block fails the valid boundary member.
- Translations: no UI text changed.

## Reviews (findings and what was done)

- Review 1: no MUST / SHOULD. Notes: contract item 4 overstated the limit (`get_tree` reads unchecked) -
  reworded; a refused Implode tree dropped the member silently (pre-existing, severity 4) - fixed with a
  probe row; the negative-control result predated the pinned corpus - rerun; contract item 1 / `zip2sfx`
  wording - fixed.
- Review 2 (1,000 cases per family): no MUST / SHOULD; the `ExplodeFile` change cannot hide a cancel or an
  I/O error. Notes: contract item 2 wording (refill after a read / MAC error) - reworded; the read-error
  and MAC paths are untested by a seam - recorded as a deviation.

## Owed to a person (the lines added to the release checklist)

- `manual-checks-owed-before-the-next-release`: a real PKZIP 1.x / 2.x archive with imploded members,
  unpacked and copied - identical to PKZIP / 7-Zip, no box (feature 490).
- The CHANGELOG entry below: `CHANGELOG.md` has no `## [Unreleased]` section (versions are the
  maintainer's), so it is not written there.

CHANGELOG entry (for the next release's section):

```text
- **Unpacking a crafted or truncated old ZIP crashed the program or wrote its memory into the file** (feature 490).
  - **Before:** when the data of an Implode member (PKZIP 1.x, method 6) ended before its declared size, the ZIP plug-in read the program's memory behind its input buffer until it had produced that size: Unpack and Copy ended the program with a crash, and until then other memory of the program went into the extracted file. A damaged Implode tree description made the member disappear without a message.
  - **Now:** the plug-in stops at the end of the member's data and shows the usual *Error in compressed data* box (Skip / Skip all / Cancel); the partial file is deleted and the other members are extracted. Valid imploded members extract byte for byte as before. Limits: tested with streams of a test encoder confirmed by 7-Zip; a real PKZIP archive is a release check.
```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- A valid Implode stream ending exactly on the 16 KiB boundary read one byte behind the buffer (harness).
- `VerifyRefill` / `InflateBufferRefill` let Inflate read one byte behind their input.
- A refused Implode tree description cancelled the member silently (review 1, severity 4) - now the
  data-error box; probe BADTREE-UNP FAIL -> PASS.

## New Inbox items (slug - title)

- none
