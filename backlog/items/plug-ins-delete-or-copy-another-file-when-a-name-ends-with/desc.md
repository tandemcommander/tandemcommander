---
title: PictView and Git Client delete another file when a name ends with a dot or a space
type: bug
status: in-progress
severity: 7
area: data-safety
source: review:542
who: agent
created: 2026-12-23
updated: 2026-12-23
verified: 2026-12-23 7b407a170
effort: M
feature: 545
related: []
depends-on: []
reason: -
---

# PictView and Git Client delete another file when a name ends with a dot or a space

## Problem

**PictView**

A picture whose name - or whose folder's name - ends with a dot or a space is shown by PictView under its own name, but Delete and
"Copy To" in the PictView window act on the file Windows reads the name as: with `dir.\photo.png` open and `dir\photo.png` beside it,
Delete removes `dir\photo.png` (with Shift for good) and the picture that is shown stays.

**Git Client**

Discard Changes of an untracked file `twin.` in the Git Client moves the file `twin` beside it to the Recycle Bin, or deletes it for good when
the Recycle Bin is not available and the user agrees; `twin.` stays. The same for a file in a folder whose name ends with a dot or a space.

## Evidence

**PictView**

Found by review 3 of feature 542 at 8872f3938, checked in the code by the run; the shell call was measured on its own, the PictView window
was not driven. Older than 542.

- `src/plugins/pictview/render1.cpp`, `MakeSHFileOpListW` (`SplU8ToWAlloc`, the plain path), used by `CRendererWindow::OnDelete` and
  `OnCopyTo` with `SHFileOperationW`; the picture itself is opened by the exact path (`SplU8ToWExtAlloc`).
- Measured: `SHFileOperationW(FO_DELETE)` on `dir.\photo.png` returned 0, `dir.\photo.png` stayed and `dir\photo.png` was gone.
- The message feature 542 shows for such items (`IDS_SHELLNAME_REFUSED`) offers View for them.

**Git Client**

Found by review 3 of feature 542 at 8872f3938, checked in the code by the run; the calls were measured on their own, the window was not
driven. Older than 542.

- `src/plugins/gitclient/gccommands.cpp`: the discard command takes `AbsPath(f.Path)` (a plain path; `SalGitIsContainedRelPath` lets such
  names through) and gives it to `GcRecycle` (`SHFileOperationW`) and, after the question, `GcDeleteTree` (`DeleteFileW`, `RemoveDirectoryW`).
- Git 2.51 lists `?? twin` and `?? twin.` as two files, so the row can be chosen.
- Measured: `SHFileOperationW(FO_DELETE)` and `DeleteFileW` on `twin.`: success, `twin.` stays, `twin` is gone.
- Other users of `AbsPath` in the plug-in (open, copy the path, the ignore rules) are to be looked at too.

## Expected

**PictView**

Delete and "Copy To" act on exactly the shown picture, or are refused with a message; never on another file. A probe drives both in the
sandbox with the pair above, with an ordinary name as the control.

**Git Client**

Discard removes exactly the chosen file, or refuses it with a message, and never another one. `src/common/salexactpath.h` holds the rule
(`SalPathWin32Alters`, `SalExactPathU8Alloc`). A probe with `twin.` beside `twin` in a repository, with an ordinary file as the control.

**All shipped plug-ins**

Every place where a shipped plug-in hands a path to the shell or to a Windows file call is listed once and judged by the same rule, so that this kind
of mistake is not found one place at a time. A check that runs with the build refuses a new such call that takes a plain path (the way
`tools/check_cp_calls.py` does it for the code page), with a marked exception where the plain path is right.

## Decisions

- The findings on PictView and on the Git Client are one item (2026-12-23)
- All shipped plug-ins are gone through and the build check is added in this item (2026-12-23)
- Every further place found on the way where a path or name leads to another file is fixed in this item at once, whatever its severity, and not put into the Inbox (instead of stop-rules rule 11) - the maintainer does not want these mistakes to come back one by one (2026-12-23)
- Other defects met in the code this item goes through are fixed in it too, whatever their severity; the Inbox is only for what lies outside that code or needs the maintainer's decision (2026-12-23)
- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants the item finished whole (2026-12-23)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, each different and recorded in `fix-log.md`, and ten review rounds with MUST findings (a stop for no progress only when three reviews in a row repeat the same MUST finding unchanged) - more rounds of testing are allowed so that the item closes successfully (2026-12-23)

## Log

- 2026-12-23 — created (source review:542)
- 2026-12-23 — added to Decisions
- 2026-12-23 — moved to Next position 2
- 2026-12-23 — verified at 7b407a170: at 7b407a170: SHFileOperationW delete and copy of dir.\photo.png act on dir\photo.png, DeleteFileW of twin. deletes twin; both plug-ins still pass the plain path
- 2026-12-23 — run started, feature 545
