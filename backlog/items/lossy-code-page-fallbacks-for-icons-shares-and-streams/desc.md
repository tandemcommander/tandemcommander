---
title: Icons, shared folders and alternate streams lose letters outside the code page
type: bug
status: open
severity: 4
area: encoding
source: manual
who: agent
created: 2026-12-20
updated: 2026-12-20
verified: -
effort: M
feature: -
related: [encoding-sites-069-chose-not-to-convert, getshobjectname-code-page-cut-server-links]
depends-on: []
reason: -
---

# Icons, shared folders and alternate streams lose letters outside the code page

## Problem

Some places turn a correct wide name into the system code page. Letters the code page does not have
become question marks or look-alikes: the icon of a program in such a folder is missing, a shared folder
with a long foreign path is not recognised, and the list of alternate streams shows question marks.

## Evidence

By reading at f48b4167:

- `src/geticon.cpp`, `SalGetIconFromPIDL`: the path from `IExtractIconW` is converted with `CP_ACP`
  without a check; `IExtractIconA` is tried first.
- `src/shares.cpp`, around line 127: `CP_ACP` fallback for share name, path and remark when the UTF-8
  form does not fit 260 bytes.
- `src/fileswn6.cpp`, around line 1862: names of alternate streams are converted with `CP_ACP`.
- `src/shiconov.cpp:266, 1029` and `src/pack1.cpp`, around lines 501 and 1005: reported by two outside
  tools, not checked.

## Expected

These places keep the name in UTF-8 or UTF-16 to the end. A name that does not fit gets a larger buffer,
never a conversion to the code page.

## Notes

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

## Log

- 2026-12-20 — created (source manual)
- 2026-12-20 — relations added
- 2026-12-20 — moved to Next
