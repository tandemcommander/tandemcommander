# Fix log - 537 PictView refuses image sizes it cannot hold

## Measured before (b8b08e795)

`probe/build.cmd <root> <engine source> <out>`, `<out>/bufharness.exe` (the engine source included whole, stand-in
decoders), `--file` with the files of `probe/fixtures.py`; the viewer by `probe/pv537_probe.ps1`.

- `CreateDIBSection` allocates 2,147,395,600 bytes and refuses 2,147,580,964 and everything above: the two
  `CopyPixels` calls after `AllocDib` never got a wrapped size.
- `TryReducedDecode`: 3 of 3 sizes above 4 GB wrapped (`probe/harness_before.txt`): 65536 x 16385 -> 262,144 bytes
  allocated and told to the decoder. Measured with a stand-in decoder; no real file that gets there was made (the
  reduction needs a decoder with scaling whose picture is still huge after it).
- Viewer (`probe/result_before.txt`, `result_before_rows.txt`; huge-3600M and over-int are in the second file - their
  files were missing in the first run): Image Information 505032704 for 4,800,000,000 bytes, -694967296 for
  3,600,000,000, 64 for 4,294,967,360.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

| Finding | Before | After |
|---|---|---|
| Thumbnail limit compared a 32-bit product (65536 x 65536 = 0); a limit from 4096 megapixels was 0 = no thumbnails | saltests rows of the old formula | `SalImageOverMegapixels` |
| Image Information showed a wrapped or negative size | above | exact |
| A crafted picture about 100,000 times wider than the window hung its viewer: the zoom became 0 and `DetermineZoomIndex` doubled it for ever; the program could not be closed | huge-row: no answer, ended by the probe | huge-row PASS |
| A flat picture whose resolutions differ (1000 x 1, 72 x 300 dpi) ended the program when turned: its height was computed as 0, "divide by zero" | flat-turn: bug report, exit 1 | flat-turn PASS |
| `OpenFromCallbacks` doubled its buffer to 0 after 2 GB (`realloc` frees, then `free` again) | by reading; all callers give the size, so not reached | refused |

## Decisions

- One rule, `src/common/salimagebuf.h`; `AllocDib` computes the sizes itself and gives them to the decoder call. The
  refusal comes after `FreeDib`, so the state after a failure is the one it was.
- The products of `WMSize` are 64-bit; the ranges stay between 1 and INT_MAX.
- WIC refuses a width of 2^31 or more when the file is opened (over-int): nothing to describe there.

## Checks

| Check | Result |
|---|---|
| `tools/check_encoding.py --strict` | TOTAL: 0 finding(s) |
| `build.cmd` | BUILD SUCCEEDED |
| `saltests` | 776782 checks, 0 failed |
| harness | 3 FAIL -> 0 FAIL; the codes of the crafted files are the same before and after |
| viewer probe | before: 8 rows FAIL (hang, crash, three wrong sizes; `result_before.txt` + `result_before_rows.txt`), after: 21 PASS, 0 FAIL (`probe/result_after.txt`), registry identical |
| pixel harness of 120 | 0 mismatching checks (`probe/regress_pix120.txt`) |

## Review

Review 1 (independent, refute first): **no MUST, no SHOULD**, six notes of severity 1 - 2. It repeated the harness on both engine
sources (3 FAIL -> 0), saltests, the encoding check and the viewer probe (21 PASS), ran four rows of the probe on a Release build
from before the fix as a negative control (6 FAIL: wrong size, hang, "divide by zero"), and sent 23 zoom, fit, turn, mirror and
scroll commands to each of 9 crafted files (216 PASS).

A round with only findings of severity 1 - 3 closes the run (maintainer's rule): notes 1 - 5 are the Inbox item
`small-leftovers-of-review-537`, note 6 (the closing texts) is done by the closing. Note 2 limits FR-001: `FillInfo` still states a wrapped
`BytesPerLine` for a width of 2^30 or more; no memory is computed from it.

After the review only the layout of comments in `src/saltests/imagebuf537_tests.inc` changed (clang-format).
