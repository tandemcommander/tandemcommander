---
title: Occupied space of compressed or sparse files fails for accented names
type: bug
status: rejected
severity: 4
area: file-ops
source: manual
who: agent
created: 2026-12-20
updated: 2026-12-21
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: merged into moving-with-permissions-reads-them-by-a-code-page-call to save runs - one run does the work of both; maintainer 2026-12-20
---

# Occupied space of compressed or sparse files fails for accented names

## Problem

Calculating occupied space asks Windows for the size on disk of each compressed or sparse file. It uses
the code-page function with a UTF-8 path, so for an accented or long path the user gets an error and the
uncompressed size is counted instead.

## Evidence

By reading at f48b4167, not driven: `src/fileswn6.cpp`, case `atCountSize`, lines 3430 and 3435,
`GetCompressedFileSize(name, ...)` with the UTF-8 path; the error is `IDS_GETCOMPRFILESIZEERROR`.
`tools/check_encoding.py --draft` does not report these lines.

## Expected

The size on disk is right for compressed and sparse files with accented, Chinese and long paths, without
an error message.

## Approach

Add a wide wrapper to `src/common/salfileio.h`. Check whether the retry with the 8.3 name is still needed.

## Notes

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

## Log

- 2026-12-20 — created (source manual)
- 2026-12-20 — relations added
- 2026-12-20 — moved to Next
- 2026-12-20 — moved to Rejected: merged into moving-with-permissions-reads-them-by-a-code-page-call to save runs - one run does the work of both; maintainer 2026-12-20
- 2026-12-21 — related item forbid-code-page-windows-file-calls-in-the-core done in feature 520
