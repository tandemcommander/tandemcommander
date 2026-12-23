# Closing report - 537-pictview-image-buffer-sizes
Backlog item: pictview-computes-image-buffer-sizes-in-32-bits - PictView computes image buffer sizes in 32 bits
Outcome: closed

## What changed

- `src/common/salimagebuf.h`: the row and the buffer size of a picture in 64 bits, refused when a 32-bit size cannot state them.
- `wicengine.cpp`: `AllocDib` and the reduced decode for thumbnails use it; a refused picture ends with the usual "Not enough memory
  to process the image."
- `thumbs.cpp`: the megapixel limit compares exact numbers. `dialogs.cpp`: Image Information shows the exact size.
- `render1.cpp`, `render2.cpp`: the ranges and the zoom of the viewer stay valid for any claimed size.

### CHANGELOG entry (no `[Unreleased]` section exists - for the maintainer to add)

- **PictView could hang or end the program on unusual pictures** (feature 537): a file claiming an extremely wide picture no longer
  hangs the viewer, and turning a very flat picture with different horizontal and vertical resolutions no longer ends the program.
  The memory for a picture is computed exactly and refused when it does not fit; Image Information shows the true size of pictures
  over 2 GB. Pictures over 2 GB in memory still cannot be shown.

## Measurements

Reduced decode of 65536 x 16385 points: before, the decoder was told 262,144 bytes (true 4,295,229,440); after, it is not asked.
This was measured with a stand-in decoder, not with a real file. The two other decodes were already protected by Windows, which
refuses such a bitmap above 2 GB. Commands and numbers: `fix-log.md`.

## Checks

Encoding guard `TOTAL: 0 finding(s)`; `build.cmd` succeeded; `saltests` 776782 checks, 0 failed; harness 3 FAIL -> 0; viewer probe 8 rows
FAIL -> 21 PASS, 0 FAIL; pixel harness of 120: 0 mismatches.

## Reviews

One round: no MUST, no SHOULD, six notes of severity 1 - 2.

## Owed to a person

No checks. The CHANGELOG entry above.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- The viewer hung on a picture about 100,000 times wider than its window.
- Division by zero after turning a flat picture with unequal resolutions.
- Wrapped or negative size in Image Information; wrapped megapixel limit; a doubled buffer size of 0 (not reachable).

## New Inbox items

- `small-leftovers-of-review-537` - PictView: 32-bit products left after feature 537, and no panel thumbnail probe
