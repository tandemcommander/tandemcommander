---
title: PictView: 32-bit products left after feature 537, and no panel thumbnail probe
type: tech-debt
status: new
severity: 2
area: pictview
source: review:537
who: agent
created: 2026-12-23
updated: 2026-12-23
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# PictView: 32-bit products left after feature 537, and no panel thumbnail probe

## Problem

1. At a zoom of 1600 % the shown size of a loaded picture with 134,217,728 points or more on one side does not fit the 32-bit number it is stored in; it would be drawn wrong. 2. The engine still states a wrapped row length for a width of 2^30 or more; nothing shipped reads it any more. 3. Three small products for thumbnails are still 32-bit; they only affect proportions, or a picture that cannot be decoded. 4. No probe makes a thumbnail of a crafted picture in a panel of the program. 5. A probe started from Git Bash fails after it restored the registry (`Get-FileHash` is not found because of an inherited module path), leaves its fixture and backup behind and exits with 1.

## Evidence

All from the review in `specs/537-pictview-image-buffer-sizes/fix-log.md`, 1 - 3 by reading. 1: `src/plugins/pictview/render1.cpp`, `WMSize`, case `eZoomGeneral` (`(int)((ZoomFactor * (__int64)XRange) / ZOOM_SCALE_FACTOR)`); not reproduced, no such picture loaded. 2: `src/plugins/pictview/wicengine.cpp`, `FillInfo`, `pv.BytesPerLine = w * 4`. 3: `src/plugins/pictview/thumbs.cpp`, `sii.Width = pvii.Width * PV_THUMB_CREATE_HEIGHT / pvii.Height` and the line like it, `wfd.Size = wfd.bytesperline * effHeight`. 4: the reduced decode is shown with a stand-in decoder, the megapixel limit by saltests. 5: `specs/098-long-path-overruns/probe/fix_probe_lib.ps1`, `Restore-Reg`; resetting `PSModulePath` helped.

## Expected

1 - 3 use the rules of `src/common/salimagebuf.h`; a probe shows the crafted files of 537 in a panel with thumbnails; the probe library works when it is started from Git Bash.

## Log

- 2026-12-23 — created (source review:537)
