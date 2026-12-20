---
title: Moving a file with its permissions fails to read them when the path is not ASCII
type: bug
status: open
severity: 5
area: file-ops
source: manual
who: agent
created: 2026-12-20
updated: 2026-12-20
verified: -
effort: S
feature: -
related: [forbid-code-page-windows-file-calls-in-the-core]
depends-on: []
reason: -
---

# Moving a file with its permissions fails to read them when the path is not ASCII

## Problem

When a user moves a file within one drive and asks to keep the permissions, the program reads them with
the code-page function and hands it a UTF-8 path. With an accented letter in the path, or with a path
over the Windows limit, the read fails and the user gets an error about permissions.

## Evidence

By reading at f48b4167, not driven: `src/worker.cpp`, `DoMoveFile`, line 5752, `GetNamedSecurityInfo(...)`
(the core is built without `UNICODE`, so this is the A function) with `sourceNameMvDir`. The error goes
to the progress dialog (`WM_USER_DIALOG`, 10). The wide wrapper `SalGetNamedSecurityInfo`
(`src/common/salfileio.h`) exists and the same file uses it at lines 1510, 1543 and 1566.
`sourceNameMvDirCopy` is `char[3 * MAX_PATH]`; check it with long paths as well.

## Expected

A move with permissions works for accented, Chinese and long paths, files and folders, and the target
keeps owner, group and access list as for an ASCII name.

## Approach

Measure on the build before: move a file with a special access list and an accented name within one NTFS drive.

## Notes

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

## Log

- 2026-12-20 — created (source manual)
- 2026-12-20 — relations added
- 2026-12-20 — moved to Next
