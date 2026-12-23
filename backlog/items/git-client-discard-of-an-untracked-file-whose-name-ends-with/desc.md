---
title: Git Client: Discard of an untracked file whose name ends with a dot or a space deletes another file
type: bug
status: new
severity: 7
area: git-client
source: review:542
who: agent
created: 2026-12-23
updated: 2026-12-23
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Git Client: Discard of an untracked file whose name ends with a dot or a space deletes another file

## Problem

Discard Changes of an untracked file `twin.` in the Git Client moves the file `twin` beside it to the Recycle Bin, or deletes it for good when
the Recycle Bin is not available and the user agrees; `twin.` stays. The same for a file in a folder whose name ends with a dot or a space.

## Evidence

Found by review 3 of feature 542 at 8872f3938, checked in the code by the run; the calls were measured on their own, the window was not
driven. Older than 542.

- `src/plugins/gitclient/gccommands.cpp`: the discard command takes `AbsPath(f.Path)` (a plain path; `SalGitIsContainedRelPath` lets such
  names through) and gives it to `GcRecycle` (`SHFileOperationW`) and, after the question, `GcDeleteTree` (`DeleteFileW`, `RemoveDirectoryW`).
- Git 2.51 lists `?? twin` and `?? twin.` as two files, so the row can be chosen.
- Measured: `SHFileOperationW(FO_DELETE)` and `DeleteFileW` on `twin.`: success, `twin.` stays, `twin` is gone.
- Other users of `AbsPath` in the plug-in (open, copy the path, the ignore rules) are to be looked at too.

## Expected

Discard removes exactly the chosen file, or refuses it with a message, and never another one. `src/common/salexactpath.h` holds the rule
(`SalPathWin32Alters`, `SalExactPathU8Alloc`). A probe with `twin.` beside `twin` in a repository, with an ordinary file as the control.

## Log

- 2026-12-23 — created (source review:542)
- 2026-12-23 — related item drag-and-drop-and-the-shell-context-menu-act-on-twin-when done in feature 542
