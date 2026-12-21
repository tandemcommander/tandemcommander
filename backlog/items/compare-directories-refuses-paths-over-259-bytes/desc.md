---
title: Compare Directories stops at paths over 259 bytes
type: bug
status: rejected
severity: 5
area: long-paths
source: manual
who: agent
created: 2026-12-20
updated: 2026-12-21
verified: -
effort: M
feature: -
related: [compare-directories-misses-a-case-only-pair-beside-a-soft]
depends-on: []
reason: merged into 259-byte-limits-kept to save runs - one run does the work of both; maintainer 2026-12-20
---

# Compare Directories stops at paths over 259 bytes

## Problem

Comparing with subfolders or by content puts full paths into 260-byte buffers. One deeper file or folder
ends the whole comparison with "name too long", although the panels and copying work with such paths.
With Chinese names about 87 letters are enough.

## Evidence

By reading at f48b4167, `src/mainwnd5.cpp`: the directory reader around line 555 (`char path[MAX_PATH]`),
the recursion around line 1228, and the comparison by content around line 1563 (`leftFilePath`,
`rightFilePath`). A path that does not fit sets `canceled` and shows `IDS_TOOLONGNAME`. The files are
then opened with wrappers that do support long paths. A Sandbox test with paths of about 300 characters
passed; it may not have reached these places. Measure first.

## Expected

Comparing by content and with subfolders works for any path the program can open. If one item really
cannot be read, the user can skip it and the rest is compared.

## Decisions

- Path and name lengths follow Windows: count UTF-16 units as Windows does, never UTF-8 bytes, and apply the limit Windows has at that place. Compatibility with Windows has priority over every other reason to keep a limit (2026-12-20)

## Notes

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

## Log

- 2026-12-20 — created (source manual)
- 2026-12-20 — relations added
- 2026-12-20 — moved to Next
- 2026-12-20 — maintainer decision 2026-12-20 recorded: lengths follow Windows
- 2026-12-20 — moved to Rejected: merged into 259-byte-limits-kept to save runs - one run does the work of both; maintainer 2026-12-20
- 2026-12-21 — related item one-path-length-rule-and-the-recycle-bin-limit done in feature 518
