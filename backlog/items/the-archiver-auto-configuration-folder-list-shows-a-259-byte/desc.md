---
title: The archiver auto-configuration folder list shows a 259-byte path cut and stores it cut
type: bug
status: rejected
severity: 2
area: long-paths
source: review:468
who: agent
created: 2026-12-12
updated: 2026-12-20
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: merged into 259-byte-limits-kept to save runs - one run does the work of both; maintainer 2026-12-20
---

# The archiver auto-configuration folder list shows a 259-byte path cut and stores it cut

## Problem

In Options > Configuration > Archivers auto-configuration, the in-place edit of a folder accepts a path of 259 UTF-8 bytes (feature 468 measures it whole), but when the folder is opened again with F2 the list hands the edit only 258 bytes of it, cut by bytes - possibly in the middle of a letter. Pressing Enter without a change then stores the shorter path, possibly ending in half a character (invalid UTF-8): the folder the user entered is silently replaced by another one.

## Evidence

Review 4 of feature 468 (reading, not driven): src/packac.cpp, the EDTLBN_GETDISPINFO edtlbGetData handler copies with strncpy_s(dispInfo->Buffer, dispInfo->BufferLen /* MAX_PATH - 1 = 259 */, path, _TRUNCATE) - at most 258 bytes plus the terminator, cut by bytes. CEditListBox::OnSaveEdit (src/edtlbwnd.cpp) accepts up to 259 bytes (SalWindowTextFitsU8(edit, MAX_PATH)). Pre-existing on main (992298da). The same mechanism was fixed for Find options in feature 468 (src/finddlg2.cpp, edtlbSetData: an unchanged cut text keeps the whole name).

## Expected

A folder of 259 bytes is shown whole in the in-place edit (copy with the buffer's real size, MAX_PATH), and a path that cannot be shown whole is never stored cut: handed back unchanged it keeps the stored path, or it is cut only at a whole letter and refused on save (CLAUDE.md: a path is never cut). A probe row: a 259-byte folder (CJK letters), F2 + Enter, the stored path unchanged.

## Decisions

- Path and name lengths follow Windows: count UTF-16 units as Windows does, never UTF-8 bytes, and apply the limit Windows has at that place. Compatibility with Windows has priority over every other reason to keep a limit (2026-12-20)

## Notes

2026-12-20: part of the long-path series that starts with `one-path-length-rule-and-the-recycle-bin-limit`.

## Log

- 2026-12-12 — created (source review:468)
- 2026-12-13 — moved to Next
- 2026-12-20 — extended after the check of the fork comparison, 2026-12-20
- 2026-12-20 — maintainer decision 2026-12-20 recorded: lengths follow Windows
- 2026-12-20 — moved to Rejected: merged into 259-byte-limits-kept to save runs - one run does the work of both; maintainer 2026-12-20
