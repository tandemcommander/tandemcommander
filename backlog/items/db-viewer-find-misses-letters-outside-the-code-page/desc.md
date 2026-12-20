---
title: DB Viewer: Find misses letters outside the system code page
type: bug
status: rejected
severity: 4
area: other-plugins
source: manual
who: agent
created: 2026-12-20
updated: 2026-12-20
verified: -
effort: S
feature: -
related: [find-files-content-search-misses-utf-16-and-letter-case]
depends-on: []
reason: merged into internal-viewer-shows-utf-16-text-as-garbage to save runs - one run does the work of both; maintainer 2026-12-20
---

# DB Viewer: Find misses letters outside the system code page

## Problem

Find in the DB Viewer converts each Unicode cell to the system code page before searching. A Cyrillic or
Chinese word is not found on a Czech system, and a search for a question mark finds such letters.

## Evidence

By reading at f48b4167: `src/plugins/dbviewer/renmain.cpp`, around line 571,
`WideCharToMultiByte(CP_ACP, WC_COMPOSITECHECK, textW, ...)`. Not driven.

## Expected

Find works with any letters in Unicode cells, also without regard to case and with regular expressions; code-page databases behave as before.

## Notes

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

## Log

- 2026-12-20 — created (source manual)
- 2026-12-20 — relations added
- 2026-12-20 — moved to Next
- 2026-12-20 — moved to Rejected: merged into internal-viewer-shows-utf-16-text-as-garbage to save runs - one run does the work of both; maintainer 2026-12-20
