---
title: Sort the remaining code-page conversions into names and real code-page data
type: tech-debt
status: rejected
severity: 3
area: encoding
source: manual
who: agent
created: 2026-12-20
updated: 2026-12-24
verified: -
effort: M
feature: -
related: []
depends-on: []
reason: merged into lossy-code-page-fallbacks-for-icons-shares-and-streams to save runs - one run does the work of both; maintainer 2026-12-20
---

# Sort the remaining code-page conversions into names and real code-page data

## Problem

About 300 lines still use the system code page. Some convert names, which is wrong; others read data that
really is in the code page, such as old text files and passwords of old configurations. Without the
distinction nobody can tell what the Windows setting "Beta: Use Unicode UTF-8" or the manifest option
`activeCodePage=UTF-8` would break.

## Evidence

Counted at f48b4167 in `src/*.cpp` and `src/*.h`: 181 lines with `CP_ACP` in the core, 123 in plug-ins, 43 with
`GetACP(`. The program does not set `activeCodePage` (`src/manifest.xml`; decided in
`specs/004-long-paths-unicode/research.md`, R3). Users can switch the whole system to code page 65001;
features 464 and 465 fixed defects of that mode.

## Expected

Every such line is sorted: a name (with the item or fix that removes it), real code-page data, or a
fallback. Data that code page 65001 would misread is named, with what it would take. The result is a
recommendation to the maintainer whether to set `activeCodePage=UTF-8`; nothing is switched on here.

## Notes

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

## Log

- 2026-12-20 — created (source manual)
- 2026-12-20 — relations added
- 2026-12-20 — moved to Next
- 2026-12-20 — moved to Rejected: merged into lossy-code-page-fallbacks-for-icons-shares-and-streams to save runs - one run does the work of both; maintainer 2026-12-20
- 2026-12-21 — dependency forbid-code-page-windows-file-calls-in-the-core done in feature 520
- 2026-12-24 — related item under-a-code-page-that-cannot-write-the-ui-language-loadstr done in feature 546
