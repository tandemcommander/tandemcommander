---
title: The internal viewer shows UTF-16 text files as garbage
type: improvement
status: open
severity: 5
area: viewer
source: manual
who: agent
created: 2026-12-20
updated: 2026-12-20
verified: -
effort: M
feature: -
related: [viewer-shows-a-short-code-page-file-ending-in-a-non-ascii, find-files-content-search-misses-utf-16-and-letter-case]
depends-on: []
reason: -
---

# The internal viewer shows UTF-16 text files as garbage

## Problem

A UTF-16 text file opened in the internal viewer shows garbage instead of text. Windows programs and
PowerShell 5.1 write such files. Only UTF-8 is recognised.

## Evidence

Seen in a Sandbox test of 0.6.1 with UTF-16 files, with a byte order mark. At f48b4167: `src/viewer2.cpp`,
around line 1067, takes only `VCE_UTF8` from the detection. Feature 015 left UTF-16 out on purpose and
expected hex mode (`specs/015-*/quickstart.md`); the program shows text mode with wrong characters.

## Expected

Files in UTF-16 LE and BE with a mark are shown as text, with find, selection, copying and line wrapping.
Files without a mark are recognised only when it is certain; otherwise the user can choose the encoding.
Large files still open at once.

## Approach

Find out how positions, searching and line wrapping depend on one byte per character; feature 015 did the
same work for UTF-8. If full support is too large, hex mode for such files is the smallest correct step.

## Notes

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

## Log

- 2026-12-20 — created (source manual)
- 2026-12-20 — relations added
- 2026-12-20 — moved to Next
