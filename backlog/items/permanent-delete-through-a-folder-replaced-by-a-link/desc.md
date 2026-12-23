---
title: Permanent delete: a folder replaced by a link while the delete runs is deleted through the link
type: bug
status: new
severity: 4
area: file-ops
source: review:542
who: agent
created: 2026-12-23
updated: 2026-12-23
verified: -
effort: M
feature: -
related: []
depends-on: []
reason: -
---

# Permanent delete: a folder replaced by a link while the delete runs is deleted through the link

## Problem

A permanent delete (F8 with *Use Recycle Bin* off, Shift+F8, and what the user agrees to delete after the Recycle Bin refused it) first
makes a list of files and folders and then deletes them by their paths. When another program replaces one of the folders by a junction or
a symbolic link in between - a question about a hidden or read-only file may stand on the screen for minutes - the paths lead into the
folder the link points to, and files of the same names are deleted there.

## Evidence

Measured by review 4 of feature 542 in Windows Sandbox, with *Use Recycle Bin* off, on the build of 89de79c0c and on the one of 723542b84:
select `A` (holding `keep.txt`) and `D` (holding a hidden folder `H`), delete; while the question about `H` is open, rename `A` and make a junction
`A` to another folder with a `keep.txt`; answer Yes - the other folder's `keep.txt` is deleted.

- The script of the panel: `CFilesWindow::BuildScriptMain`, `BuildScriptDir` (`src/fileswn*.cpp`); the worker: `ocDeleteFile`, `ocDeleteDir`
  (`src/worker.cpp`). Neither looks at the folders above an item again.
- `src/saldelscript.cpp` (feature 542) looks at every folder again after its own questions (`OpenFolderReplaced`, `LeadsThroughLinkNow`); what
  happens later, during the worker's questions, is open there too.
- Trap: a check of "is a folder above the item a link" alone is wrong. The panel may stand in a junction, and in the Tree view an item may
  lie in an expanded junction: only the folders from the selected item down count, and the worker does not know today which item was selected.

## Expected

A permanent delete never deletes through a folder that became a link after the user chose it: such an item is reported and stays. The check
is made by the worker just before it deletes, for the panel, the Find window and the source of a Move; ordinary deletes are not slower in
a way the user notices, and a delete in a panel standing in a junction or in an expanded junction of the Tree view works as before.

## Log

- 2026-12-23 — created (source review:542)
