---
title: Delete to the Recycle Bin leaves what the Recycle Bin refuses although the user chose to delete it permanently
type: bug
status: rejected
severity: 5
area: file-ops
source: measure:523
who: agent
created: 2026-12-21
updated: 2026-12-23
verified: -
effort: M
feature: -
related: [copy-refuses-a-file-whose-name-ends-with-a-dot-or-a-space, recycle-bin-delete-reads-the-short-form-of-every-item-before]
depends-on: []
reason: merged into drag-and-drop-and-the-shell-context-menu-act-on-twin-when to save runs - one run does the work of both; maintainer 2026-12-23
---

# Delete to the Recycle Bin leaves what the Recycle Bin refuses although the user chose to delete it permanently

## Problem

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

## Evidence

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

## Expected

Items the user agreed to delete permanently are deleted - by the program's own delete (the worker, which
handles long paths and these names, except the dot/space names of
`copy-refuses-a-file-whose-name-ends-with-a-dot-or-a-space`) rather than the shell; a folder whose content the
shell cannot handle is set aside and offered like the others instead of ending in the shell's "Item not
found".

## Notes

Not fixed in feature 523 although of severity 5 (stop-rules rule 11, the exception "a fix that would bend a
safety rule"): the fix changes the engine that permanently deletes the user's data in the flow of 518's standing
rule (CLAUDE.md: "A delete to the Recycle Bin goes through `CShellDelete` ... what it would delete permanently is
set aside, never destroyed without the user's Yes"), and the `s` case needs a pre-scan of a folder's content
before the shell runs - a design of its own, with its own review. The suite keeps the two rows KNOWN with this
item's slug (review of 523 asked for the reason to be named).

## Log

- 2026-12-21 — created (source measure:523)
- 2026-12-21 — set related=copy-refuses-a-file-whose-name-ends-with-a-dot-or-a-space,recycle-bin-delete-reads-the-short-form-of-every-item-before
- 2026-12-23 — moved to Rejected: merged into drag-and-drop-and-the-shell-context-menu-act-on-twin-when to save runs - one run does the work of both; maintainer 2026-12-23
