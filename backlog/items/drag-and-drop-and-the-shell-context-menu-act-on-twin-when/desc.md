---
title: Names ending with a dot or space, long paths: wrong item in shell actions, deletes
type: bug
status: in-progress
severity: 6
area: file-ops
source: review:523
who: agent
created: 2026-12-22
updated: 2026-12-23
verified: 2026-12-23 89de79c0c
effort: L
feature: 542
related: [copy-refuses-a-file-whose-name-ends-with-a-dot-or-a-space, delete-to-the-recycle-bin-leaves-what-the-recycle-bin, recycle-bin-delete-reads-the-short-form-of-every-item-before]
depends-on: []
reason: -
---

# Names ending with a dot or space, long paths: wrong item in shell actions, deletes

## Problem

When a folder holds both `twin.` (a name ending with a dot, from another system or an archive) and `twin`, dragging `twin.` out of a panel, or using Copy / Cut / Properties of the shell context menu on it, gives the receiver `twin` - the other item. A drag with Shift or a Cut followed by a paste moves the wrong file. The same holds for a name ending with a space (`gap ` beside `gap`) and for a folder with such a name on the way.

Merged from `delete-to-the-recycle-bin-leaves-what-the-recycle-bin` (Delete to the Recycle Bin leaves what the Recycle Bin refuses although the user chose to delete it permanently):

Delete (F8) with the default Recycle Bin, measured in Windows Sandbox (feature 523's suite, state
cp1250-lpe1, Release build of 443eda7f2 + 523's changes):

- A folder holding a path the Recycle Bin will not take (the 32,000-character chain `lp`, or the folder `c`
  of 255-unit names) is set aside and the program asks "Windows cannot move these items to the Recycle Bin
  ... Do you want to delete them permanently?". After **Yes** nothing is deleted: "These items were not
  deleted (2): C:\A\c (122) The data area passed to a system call is too small. C:\A\s" - and for `lp` "These
  items were not deleted (1): C:\A\lp" without a reason.
- A folder holding names the shell trims or reads as devices (`dot.`, `space `, `CON`, `aux`, `LPT1` inside
  `s`) stops the shell's operation with its own window "Item not found" (`s`); after Skip the folder stays.

The user is told and nothing is lost, but the permanent delete the user agreed to does not happen. The
program's own delete (Configuration "Use Recycle Bin" off) deletes `c` and `lp` in the same run.

Merged from `copy-refuses-a-file-whose-name-ends-with-a-dot-or-a-space` (Copy and permanent delete refuse a file whose name ends with a dot or a space):

Copying (F5) a file whose name ends with a dot or a space (`dot.`, `space `; such names come from other
systems, archives or programs that write through `\\?\`) stops with "Error Opening File ... (123) The
filename, directory name, or volume label syntax is incorrect". The user can only skip the file. A folder
with such a name (`folder.`) is copied, and Move (F6) moves both, so the program treats the same names
differently by operation.

The program's own permanent delete (Configuration "Use Recycle Bin" off, or after Shift) refuses the same
files: "Error Deleting File ... C:\A\s\dot. (123)", and the folder holding them stays.

## Evidence

- Review 3 of feature 523 (specs/523-regression-suite/fix-log.md, section Review, round 3, NOTE 1), measured on Windows 11 build 26300: `SHParseDisplayName` of `...\tw\twin.` returns `...\tw\twin`, of `...\tw\twin.\inside` returns `...\tw\twin\inside`, when both folders exist.
- Drag and drop builds its data object through the shell from the panel's plain path: `CreateIDataObject(shellPath, ...)` (src/shellsup.cpp, the drag route), the context menu through `CreateIContextMenu2` - both parse the plain path with the shell.
- Feature 523 fixed only Ctrl+C / Ctrl+X: a selection with such a name never goes through the shell's parser there; the program's own CF_HDROP carries the `\\?\` form (src/common/salexactpath.h, `ClipboardSelectionNeedsExactPaths` in src/shellsup.cpp). Older than 523.

Merged from `delete-to-the-recycle-bin-leaves-what-the-recycle-bin` (Delete to the Recycle Bin leaves what the Recycle Bin refuses although the user chose to delete it permanently):

- Suite rows `delete_unicode` (`disk: 24 items left [c, s]`) and `delete_long` (`disk: 320 items left [lp]`);
  rows `delete_perm_unicode` / `delete_perm_long` (the worker) delete `c` and `lp`. Logs of the run:
  dialogs as quoted above (the sandbox's Windows is Czech, so the system texts are Czech there).
- `src/fileswn8.cpp` `CFilesWindow::DeleteThroughRecycleBin`: `del.Run(..., SHDEL_RECYCLE)`, then for the
  items set aside and confirmed `del.Run(..., SHDEL_PERMANENT)` - the permanent delete also goes through
  `CShellDelete` (`src/salshdelete.cpp`, `RunOperation(owner, SHDEL_PERMANENT ...)`), i.e. `IFileOperation`
  in the COM surrogate, which feature 518 measured as "not long-path aware - as deep as File Explorer".
  Items set aside because their paths are too long for the shell are then handed to the shell again.
- The shell trims a name ending with a dot or a space (518's own trap list); 518 refuses such a name when it
  is selected (`ShowRecycleBinNameError518`), not when it is inside a selected folder.

Merged from `copy-refuses-a-file-whose-name-ends-with-a-dot-or-a-space` (Copy and permanent delete refuse a file whose name ends with a dot or a space):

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

Dragging, and the shell context menu's Copy / Cut / Properties, act on exactly the selected item: a selection with a name Win32 would read as another item either goes as an exact path (the program's own data object with the `\\?\` form, as Ctrl+C does since 523) or the action is refused with a clear message - never on the other item.

Merged from `delete-to-the-recycle-bin-leaves-what-the-recycle-bin` (Delete to the Recycle Bin leaves what the Recycle Bin refuses although the user chose to delete it permanently):

Items the user agreed to delete permanently are deleted - by the program's own delete (the worker, which
handles long paths and these names, except the dot/space names of
`copy-refuses-a-file-whose-name-ends-with-a-dot-or-a-space`) rather than the shell; a folder whose content the
shell cannot handle is set aside and offered like the others instead of ending in the shell's "Item not
found".

Merged from `copy-refuses-a-file-whose-name-ends-with-a-dot-or-a-space` (Copy and permanent delete refuse a file whose name ends with a dot or a space):

The permanent delete deletes such a file. Copy reads and writes it under its own name, as Move and the
folder copy do - or, if a target
name ending with a dot or a space is not wanted (ordinary programs cannot open it, the rule of features
317 / 318 for Pack), it says so clearly before the copy instead of an "invalid name" error per file.

## Decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants the item finished whole (2026-12-23)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, each different and recorded in `fix-log.md`, and ten review rounds with MUST findings (a stop for no progress only when three reviews in a row repeat the same MUST finding unchanged) - more rounds of testing are allowed so that the item closes successfully (2026-12-23)

## Notes

Severity 6: a move can act on another file than the one selected (the rare case of two names that differ
only by a trailing dot or space). Not verified by driving a real drag or the context menu (the reviewer
measured the shell's parser and read the routes); the program's own copy and move (F5 / F6) and the
Recycle Bin route (`ShellDeletePathIsExact`, 518) are not affected.

Merged from `delete-to-the-recycle-bin-leaves-what-the-recycle-bin` (Delete to the Recycle Bin leaves what the Recycle Bin refuses although the user chose to delete it permanently):

Not fixed in feature 523 although of severity 5 (stop-rules rule 11, the exception "a fix that would bend a
safety rule"): the fix changes the engine that permanently deletes the user's data in the flow of 518's standing
rule (CLAUDE.md: "A delete to the Recycle Bin goes through `CShellDelete` ... what it would delete permanently is
set aside, never destroyed without the user's Yes"), and the `s` case needs a pre-scan of a folder's content
before the shell runs - a design of its own, with its own review. The suite keeps the two rows KNOWN with this
item's slug (review of 523 asked for the reason to be named).

Merged from `copy-refuses-a-file-whose-name-ends-with-a-dot-or-a-space` (Copy and permanent delete refuse a file whose name ends with a dot or a space):

Not fixed in feature 523 (severity 4 would be fixed there): the guard protects against copying a
different file, so lifting it needs an audit of every call of the copy worker on the source and target
names (attributes, times, streams, security, the overwrite checks) for a non-extended API that would trim
the name - a data-safety change of its own (stop-rules rule 11, a fix that would bend a safety rule). The
suite keeps the row as KNOWN with this item's slug until it is done.

2026-12-23: the maintainer merged related items into this one to save runs; every *Expected* above, its own and the merged ones, is part of this item.

## Log

- 2026-12-22 — created (source review:523)
- 2026-12-23 — Problem of delete-to-the-recycle-bin-leaves-what-the-recycle-bin merged in
- 2026-12-23 — Evidence of delete-to-the-recycle-bin-leaves-what-the-recycle-bin merged in
- 2026-12-23 — Expected of delete-to-the-recycle-bin-leaves-what-the-recycle-bin merged in
- 2026-12-23 — Notes of delete-to-the-recycle-bin-leaves-what-the-recycle-bin merged in
- 2026-12-23 — Problem of copy-refuses-a-file-whose-name-ends-with-a-dot-or-a-space merged in
- 2026-12-23 — Evidence of copy-refuses-a-file-whose-name-ends-with-a-dot-or-a-space merged in
- 2026-12-23 — Expected of copy-refuses-a-file-whose-name-ends-with-a-dot-or-a-space merged in
- 2026-12-23 — Notes of copy-refuses-a-file-whose-name-ends-with-a-dot-or-a-space merged in
- 2026-12-23 — merged with delete-to-the-recycle-bin-leaves-what-the-recycle-bin, copy-refuses-a-file-whose-name-ends-with-a-dot-or-a-space to save runs (maintainer 2026-12-23)
- 2026-12-23 — merge note
- 2026-12-23 — moved to Next position 4
- 2026-12-23 — maintainer decisions of the batch of 2026-12-23
- 2026-12-23 — verified at 89de79c0c: confirmed at 89de79c0c: a plain drop and the shell parse twin. as twin (measured, the other file was moved); a folder with a lone dot. is refused by the shell; copy and delete of dot. are guarded with error 123
- 2026-12-23 — run started, feature 542
