---
title: Find Files misses text in UTF-16 files and accented letters in other case
type: improvement
status: rejected
severity: 5
area: panels-ui
source: manual
who: agent
created: 2026-12-20
updated: 2026-12-22
verified: -
effort: L
feature: -
related: []
depends-on: []
reason: merged into internal-viewer-shows-utf-16-text-as-garbage to save runs - one run does the work of both; maintainer 2026-12-20
---

# Find Files misses text in UTF-16 files and accented letters in other case

## Problem

Searching inside files compares bytes. Text in UTF-16 files is not found at all, and without "case
sensitive" an accented word is found only in the same case: "žlutý" does not find "ŽLUTÝ". The user
gets no hint that files were left out.

## Evidence

Seen in Sandbox tests of 0.6.1 (`find_content_ascii_all`, `find_content_Zlut_ci`). At f48b4167:
`src/common/moore.cpp`, `CSearchData::SetFlags` folds the pattern byte by byte with `LowerCase`;
`src/find.cpp`, around line 1190, searches the raw bytes.

## Expected

Content search finds the text in UTF-8, UTF-16 LE and BE files and in the system code page, and ignores
case for letters of all languages. Searching in hex mode stays byte by byte. The speed on large folders
of ASCII files does not fall noticeably; measured.

## Approach

Detect the encoding per file with the rule of the viewer. Search by the encoded pattern with both cases
of each letter, instead of converting whole files. Keep regular expressions in mind: decide and say what
they support.

## Notes

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

## Log

- 2026-12-20 — created (source manual)
- 2026-12-20 — relations added
- 2026-12-20 — moved to Next
- 2026-12-20 — moved to Rejected: merged into internal-viewer-shows-utf-16-text-as-garbage to save runs - one run does the work of both; maintainer 2026-12-20
- 2026-12-22 — related item internal-viewer-shows-utf-16-text-as-garbage done in feature 530
