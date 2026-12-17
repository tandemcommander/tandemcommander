---
title: PictView Image Properties shows Compression: No error.
type: bug
status: new
severity: 2
area: pictview
source: review:511
who: agent
created: 2026-12-17
updated: 2026-12-18
verified: 2026-12-18 38734c3b
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# PictView Image Properties shows Compression: No error.

## Problem

The Compression field of the PictView Image Properties dialog shows the text No error. instead of the compression of the image.

## Evidence

At `7661b3d2`: `src/plugins/pictview/dialogs.cpp:258` (Image Properties dialog) does
`SetDlgItemTextA(HWindow, IDC_IMGPROP_COMPR, PVW32DLL.PVGetErrorText(PVII->Compression))` - a
compression code (`PVCS_*`) is passed to the error-text function; the WIC engine's
`WicGetErrorText` (`src/plugins/pictview/wicengine.cpp:1127`) answers `PVC_OK` (0) with
"No error.". Seen in both themes in the captures of feature 511
(`specs/511-dark-pictview-menus/probe/captures_after/dlg_info_*.png`), reported by a verification
agent of 511 (pre-existing, outside 511's scope).

## Expected

The field names the compression of the image, or stays empty when unknown.

## Log

- 2026-12-17 — created (source review:511)
- 2026-12-18 — verified at 38734c3b: still true at 38734c3b: src/plugins/pictview/dialogs.cpp:258 still passes PVII->Compression to PVGetErrorText (unchanged by 512 / 513)
