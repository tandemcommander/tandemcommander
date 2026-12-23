---
title: Copy and permanent delete refuse a file whose name ends with a dot or a space
type: bug
status: rejected
severity: 4
area: file-ops
source: measure:523
who: agent
created: 2026-12-21
updated: 2026-12-23
verified: -
effort: M
feature: -
related: []
depends-on: []
reason: merged into drag-and-drop-and-the-shell-context-menu-act-on-twin-when to save runs - one run does the work of both; maintainer 2026-12-23
---

# Copy and permanent delete refuse a file whose name ends with a dot or a space

## Problem

Copying (F5) a file whose name ends with a dot or a space (`dot.`, `space `; such names come from other
systems, archives or programs that write through `\\?\`) stops with "Error Opening File ... (123) The
filename, directory name, or volume label syntax is incorrect". The user can only skip the file. A folder
with such a name (`folder.`) is copied, and Move (F6) moves both, so the program treats the same names
differently by operation.

The program's own permanent delete (Configuration "Use Recycle Bin" off, or after Shift) refuses the same
files: "Error Deleting File ... C:\A\s\dot. (123)", and the folder holding them stays.

## Evidence

- Measured by the regression suite of feature 523 (`tools/regression`, row `copy_unicode`, state
  cp1250-lpe1, 2026-12-21, build of 443eda7f2): of the 127 items of the Unicode group, `s\dot.` and
  `s\space ` are missing in the target; the dialog "Error Opening File" names `C:\A\s\dot.` with error
  123. The row `move_unicode` moves them (127 OK).
- `src/worker.cpp`, the file copy (`DoCopyFile`, at 443eda7f2 near line 4551): `invalidSrcName =
  FileNameIsInvalid(op->SourceName, TRUE)` and the same for the target; an invalid source never reaches
  `SalCreateFile` and `OPEN_IN_ERROR` reports `ERROR_INVALID_NAME`. The comment says why: "CreateFile
  would trim the spaces/dots and copy a different file". `FileNameIsInvalid` is in `src/salamdr5.cpp`.
- Suite row `delete_perm_unicode` (same run): `disk: 3 items left [s]` - `s\dot.`, `s\space ` and their
  folder; the worker's delete reports error 123 for `C:\A\s\dot.`.
- Since feature 004 `SalCreateFile` (`src/common/salfileio.cpp`) always opens the extended form
  (`SalPathToWExtAlloc`), where Windows trims nothing - so the opening itself no longer reads another file.

## Expected

The permanent delete deletes such a file. Copy reads and writes it under its own name, as Move and the
folder copy do - or, if a target
name ending with a dot or a space is not wanted (ordinary programs cannot open it, the rule of features
317 / 318 for Pack), it says so clearly before the copy instead of an "invalid name" error per file.

## Notes

Not fixed in feature 523 (severity 4 would be fixed there): the guard protects against copying a
different file, so lifting it needs an audit of every call of the copy worker on the source and target
names (attributes, times, streams, security, the overwrite checks) for a non-extended API that would trim
the name - a data-safety change of its own (stop-rules rule 11, a fix that would bend a safety rule). The
suite keeps the row as KNOWN with this item's slug until it is done.

## Log

- 2026-12-21 — created (source measure:523)
- 2026-12-21 — set title=Copy and permanent delete refuse a file whose name ends with a dot or a space
- 2026-12-21 — extended: the permanent delete refuses the same names (suite row delete_perm_unicode)
- 2026-12-23 — moved to Rejected: merged into drag-and-drop-and-the-shell-context-menu-act-on-twin-when to save runs - one run does the work of both; maintainer 2026-12-23
