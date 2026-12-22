---
title: Viewer, Find Files and DB Viewer: UTF-16 text and letters outside the code page
type: improvement
status: in-progress
severity: 5
area: viewer
source: manual
who: agent
created: 2026-12-20
updated: 2026-12-22
verified: 2026-12-22 c76f6405b
effort: L
feature: 530
related: [db-viewer-find-misses-letters-outside-the-code-page, find-files-content-search-misses-utf-16-and-letter-case, viewer-shows-a-short-code-page-file-ending-in-a-non-ascii]
depends-on: []
reason: -
---

# Viewer, Find Files and DB Viewer: UTF-16 text and letters outside the code page

## Problem

A UTF-16 text file opened in the internal viewer shows garbage instead of text. Windows programs and
PowerShell 5.1 write such files. Only UTF-8 is recognised.

Merged from `find-files-content-search-misses-utf-16-and-letter-case` (Find Files misses text in UTF-16 files and accented letters in other case):

Searching inside files compares bytes. Text in UTF-16 files is not found at all, and without "case
sensitive" an accented word is found only in the same case: "žlutý" does not find "ŽLUTÝ". The user
gets no hint that files were left out.

Merged from `db-viewer-find-misses-letters-outside-the-code-page` (DB Viewer: Find misses letters outside the system code page):

Find in the DB Viewer converts each Unicode cell to the system code page before searching. A Cyrillic or
Chinese word is not found on a Czech system, and a search for a question mark finds such letters.

## Evidence

Seen in a Sandbox test of 0.6.1 with UTF-16 files, with a byte order mark. At f48b4167: `src/viewer2.cpp`,
around line 1067, takes only `VCE_UTF8` from the detection. Feature 015 left UTF-16 out on purpose and
expected hex mode (`specs/015-*/quickstart.md`); the program shows text mode with wrong characters.

Merged from `find-files-content-search-misses-utf-16-and-letter-case` (Find Files misses text in UTF-16 files and accented letters in other case):

Seen in Sandbox tests of 0.6.1 (`find_content_ascii_all`, `find_content_Zlut_ci`). At f48b4167:
`src/common/moore.cpp`, `CSearchData::SetFlags` folds the pattern byte by byte with `LowerCase`;
`src/find.cpp`, around line 1190, searches the raw bytes.

Merged from `db-viewer-find-misses-letters-outside-the-code-page` (DB Viewer: Find misses letters outside the system code page):

By reading at f48b4167: `src/plugins/dbviewer/renmain.cpp`, around line 571,
`WideCharToMultiByte(CP_ACP, WC_COMPOSITECHECK, textW, ...)`. Not driven.

## Expected

Files in UTF-16 LE and BE with a mark are shown as text, with find, selection, copying and line wrapping.
Files without a mark are recognised only when it is certain; otherwise the user can choose the encoding.
Large files still open at once.

Merged from `find-files-content-search-misses-utf-16-and-letter-case` (Find Files misses text in UTF-16 files and accented letters in other case):

Content search finds the text in UTF-8, UTF-16 LE and BE files and in the system code page, and ignores
case for letters of all languages. Searching in hex mode stays byte by byte. The speed on large folders
of ASCII files does not fall noticeably; measured.

Merged from `db-viewer-find-misses-letters-outside-the-code-page` (DB Viewer: Find misses letters outside the system code page):

Find works with any letters in Unicode cells, also without regard to case and with regular expressions; code-page databases behave as before.

## Decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20)

## Approach

Find out how positions, searching and line wrapping depend on one byte per character; feature 015 did the
same work for UTF-8. If full support is too large, hex mode for such files is the smallest correct step.

Merged from `find-files-content-search-misses-utf-16-and-letter-case` (Find Files misses text in UTF-16 files and accented letters in other case):

Detect the encoding per file with the rule of the viewer. Search by the encoded pattern with both cases
of each letter, instead of converting whole files. Keep regular expressions in mind: decide and say what
they support.

## Notes

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

Merged from `find-files-content-search-misses-utf-16-and-letter-case` (Find Files misses text in UTF-16 files and accented letters in other case):

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

Merged from `db-viewer-find-misses-letters-outside-the-code-page` (DB Viewer: Find misses letters outside the system code page):

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

2026-12-20: the maintainer merged related items into this one to save runs; every *Expected* above, its own and the merged ones, is part of this item.

## Log

- 2026-12-20 — created (source manual)
- 2026-12-20 — relations added
- 2026-12-20 — moved to Next
- 2026-12-20 — Problem of find-files-content-search-misses-utf-16-and-letter-case merged in
- 2026-12-20 — Evidence of find-files-content-search-misses-utf-16-and-letter-case merged in
- 2026-12-20 — Expected of find-files-content-search-misses-utf-16-and-letter-case merged in
- 2026-12-20 — Approach of find-files-content-search-misses-utf-16-and-letter-case merged in
- 2026-12-20 — Notes of find-files-content-search-misses-utf-16-and-letter-case merged in
- 2026-12-20 — Problem of db-viewer-find-misses-letters-outside-the-code-page merged in
- 2026-12-20 — Evidence of db-viewer-find-misses-letters-outside-the-code-page merged in
- 2026-12-20 — Expected of db-viewer-find-misses-letters-outside-the-code-page merged in
- 2026-12-20 — Notes of db-viewer-find-misses-letters-outside-the-code-page merged in
- 2026-12-20 — merged with find-files-content-search-misses-utf-16-and-letter-case, db-viewer-find-misses-letters-outside-the-code-page to save runs (maintainer 2026-12-20)
- 2026-12-20 — merge note
- 2026-12-20 — maintainer decisions 2026-12-20: never split, ten attempts
- 2026-12-22 — verified at c76f6405b: reproduced at c76f6405b with a hidden-desktop probe: UTF-16 opens as code page or hex, Find Files finds only UTF-8 with the exact case, DB Viewer finds question marks
- 2026-12-22 — run started, feature 530
