---
title: PictView's Exif library is libexif 0.6.20 or older, without fixes since 2012
type: bug
status: in-progress
severity: 7
area: pictview
source: analysis:2026_12_13
who: both
created: 2026-12-13
updated: 2026-12-14
verified: 2026-12-14 26410254
effort: L
feature: 485
related: [sbom-and-vendored-cve-check-per-release, update-vendored-zlib-sqlite-libssh2, pictview-update-thumbnail-142-leftovers, pictview-no-exif-command-and-no-automatic-turn-for-tiff-and]
depends-on: []
reason: -
---

# PictView's Exif library is libexif 0.6.20 or older, without fixes since 2012

## Problem

`plugins\pictview\exif.dll` compiles a vendored libexif that predates 0.6.21: it has
`exif_entry_format_value` but none of the 2012, 2020 or later upstream fixes, and the source
carries no version marker. In the compiled code a crafted JPEG reaches a stack buffer overflow while
formatting RATIONAL values (the CVE-2012-2814 class, into `char value[256]`), an integer divide by
zero in the Nikon lens maker note (CVE-2012-2837), an unterminated UTF-16 read for XP_* tags
(CVE-2012-2813), the 3-byte off-by-one of CVE-2012-2840 and small over-reads in the Olympus loader.
It is reached by the *Exif information* command (live since 267) and by *Update Thumbnail*.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-006; [Codex](../../../analysis/2026_12_13/analysis_codex_sol_6_2_high_2026_12_13.md) SEC-18 (its library table does not list libexif)

Verified at 1c165131 by reading:
- `src/plugins/pictview/exif/libexif/exif-entry.c:449`, `:538-580` (`strncat(val, b, maxlen)` with
  `maxlen -= 2` wrapping), `:1352-1359`; `exif-utils.c:220-245`;
  `olympus/mnote-olympus-entry.c:571-573`; `olympus/exif-mnote-data-olympus.c:324-329`.
- `src/plugins/pictview/exif/exif.c` `show_entry` `:50-57`, `:138`; callers
  `src/plugins/pictview/dialogs.cpp:1586-1676`, `thumbs.cpp:440`.
- Local patches only `5fa84a05` (132, the IFD1 guard in `exif-data.c`) and `ce42473f` (142, the
  wide loader). Built and shipped as `Release_x64/plugins/pictview/exif.dll`.
- Plain viewing, auto-rotation and panel thumbnails go through WIC (`render1.cpp:1819`), not
  exif.dll.
- Not defects (the analysis's sites): `exif-data.c:393` (n is 16-bit, checked first), the Canon
  multiply (`size_t` on x64, bounds-checked), `/FORCE:MULTIPLE` (an SDK workaround).

## Expected

A decision first (who: both): either (a) update to libexif 0.6.25 and re-apply the local patches
(the 132 guard if still needed, the 142 wide loader, `exif.def` ordinals @1-@8 kept), or (b) read
Exif for the information dialog through WIC (`IWICMetadataQueryReader`, already used for
orientation) and keep libexif only behind *Update Thumbnail*, updated. Either way the exact
upstream version and patch list are recorded; a mutation run (the ASan harness of 132/135) shows no
crash.

## Notes

Severity 7: a memory write, but only behind an explicit command on a crafted photo. Whether the
code is 0.6.19 or 0.6.20 needs a diff against the upstream tarballs; it does not change the work.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
- 2026-12-14 — verified at 26410254: ASan harness over the vendored libexif at 26410254: crafted RATIONAL stack-buffer-overflow, XPTitle heap over-read, Nikon lens divide by zero all reproduce; code = 0.6.20 + a few pre-0.6.21 commits
- 2026-12-14 — run started, feature 485
