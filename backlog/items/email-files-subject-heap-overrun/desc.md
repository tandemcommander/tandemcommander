---
title: E-mail command: two files, the first with a long name, overrun the heap
type: bug
status: new
severity: 6
area: file-ops
source: review:542
who: agent
created: 2026-12-23
updated: 2026-12-23
verified: -
effort: S
feature: -
related: [email-files-deep-folder-with-mapi-client]
depends-on: []
reason: -
---

# E-mail command: two files, the first with a long name, overrun the heap

## Problem

Files > E-mail with two or more files writes behind the end of a heap block when the first of them has a longer name
than the rest of the list needs. The program can crash at once or later, also in another operation.
A second, not measured, suspicion on the same route: the file names go to the mail program as UTF-8 through a code-page function, so
attachments with accented names may not be found.

## Evidence

Read in the code at 279b4be48 by the independent review of feature 542 and checked by the run; not run with a mail client.

- `src/mapi.cpp`, `CSimpleMAPI::SendMail`, the loop that builds the subject: the separator is copied with
  `memcpy(p, ", ", len)`, where `len` is the length of the file name just written, not 2. It reads behind the text `", "` and
  writes `len` bytes; the block was allocated for the names and 2 bytes per file (`subjectSize`).
- Example: a file with a 200-byte name followed by `a.txt`: about 10 bytes are left, 200 are written.
- Same function: `MapiFileDesc::lpszPathName` / `lpszFileName` get the core's UTF-8 names; the function looked up is `MAPISendMail`
  (code page), not `MAPISendMailW`.

## Expected

The separator is written with its own length, checked by a unit test of the subject text (a pure function) or under page heap. It is
measured whether a mail program gets a file with an accented name; when not, `MAPISendMailW` is used when the system has it.

## Log

- 2026-12-23 — created (source review:542)
