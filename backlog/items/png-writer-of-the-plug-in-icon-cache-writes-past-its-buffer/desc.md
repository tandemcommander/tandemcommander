---
title: PNG writer of the plug-in icon cache can write past its heap buffer
type: bug
status: open
severity: 3
area: plugin-api
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# PNG writer of the plug-in icon cache can write past its heap buffer

## Problem

pnglite's `png_write_idats` allocates exactly the raw size, compresses into `chunk+4` with that
capacity and appends the CRC, so poorly compressible data writes up to 8 bytes past the buffer; the
return value of `compress` is ignored. The core uses it to store each plug-in's icon list in the
registry when the configuration is saved.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-046 (PNGLite part)

Read at 1c165131: `src/common/dep/pnglite/pnglite.c:494-521`, `png_set_data` `:931-951`;
`src/iconlist.cpp:2108-2160` `CIconList::SaveToPNG`; `src/plugins2.cpp:141-152`, `:1720`
`SaveIconList`.

## Expected

The chunk is sized `compressBound(size) + 8` and the result of `compress` is checked (on failure no
cache value is written and the icons are rebuilt at the next start), with a saltests check on
incompressible data; or the cache uses WIC and pnglite goes. Review the read side (`LoadIconList`)
in the same change.

## Notes

The input is icons from loaded plug-ins (trusted code): a latent defect, not an attack path.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
