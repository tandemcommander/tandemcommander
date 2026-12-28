---
title: Alt+1 says nothing where the Tree view is not supported
type: improvement
status: in-progress
severity: 4
area: panels-ui
source: manual
who: agent
created: 2026-12-28
updated: 2026-12-28
verified: 2026-12-28 9d00d893e
effort: S
feature: 565
related: []
depends-on: []
reason: -
---

# Alt+1 says nothing where the Tree view is not supported

## Problem

In a phone (Portable Devices), on FTP / SFTP, in the Registry and other plug-in panels, and in an archive, the user chooses the Tree view (Alt+1, the list of views in the *Left* / *Right* menu, the *Views* button) and no tree appears: the panel shows *Detailed*, or does not change at all when it was *Detailed* already. Nothing says why, so it looks like a broken function.

## Evidence

Reported by the maintainer on 2026-12-28 from a real phone after features 562 / 563.

By design of feature 454 (`specs/454-panel-tree-view/spec.md`, FR-003 and the edge case *Archives and plug-in file systems*: "Alt+1 there shows no error"): the tree is a view of a disk. At 90e935ac9 `CFilesWindow::SelectViewTemplate()` (`src/fileswn2.cpp`) turns view 0 into *Detailed* when `!Is(ptDisk)`, sets `TreeWanted` and tells nobody; `IsTreeActive()` (`src/fileswnt.cpp`) needs `Is(ptDisk)`.

The user's own choice comes from three places: Alt+digit in the panel (`src/fileswn0.cpp`), Alt+digit in the command line (`src/editwnd.cpp`), the commands `CM_ACTIVEMODE_*`, `CM_LEFTMODE_*`, `CM_RIGHTMODE_*` (`src/mainwnd3.cpp`: menus, *Views* button). Alt + mouse wheel (`src/filesbx1.cpp`) goes through all the views. The other callers (start, tabs, configuration, plug-ins) are not a choice of the user. Read in the code, not run.

## Expected

- **The user chooses Tree** (Alt+1 in the panel or in the command line, the menus, the *Views* button) in a panel that does not show a disk folder - any plug-in file system and any archive: one short message box says that the Tree view is not supported there and is available for folders on a disk. Once for each such choice, for the panel the choice was made for.
- **A panel that shows a tree goes to such a place** (FTP, SFTP, a phone, another plug-in, an archive): the information line below the panel says that the Tree view is not supported there and *Detailed* is shown. No box and nothing to confirm. The note stays until the user moves the focus or selects something, or the panel goes elsewhere; then the line shows its usual content. Going deeper inside the same place does not show it again.
- Nothing is shown on a disk (local, removable, network), at the start, on a change of tabs or of the configuration, or when Alt + mouse wheel passes through the views.
- What happens to the view stays as it is: the panel shows *Detailed* and the tree comes back on a disk.
- The texts are in all 11 languages and fit.

## Decisions

- The Tree view is not extended to plug-in file systems - it is all right that they do not support it, only the user has to be told (2026-12-28)
- The message is shown everywhere the tree is not supported: not only on a phone, also in the other plug-ins without it (2026-12-28)
- It stays a simple message (2026-12-28)
- When a panel with a tree is switched to FTP or a phone, something is shown to the user as well (2026-12-28)

## Approach

1. **The choice:** one helper of the panel, called by the three places of the user's choice after the view was set (Tree chosen and the panel not on a disk): `SalMessageBox` with the information icon and a new string next to the other `IDS_TREE_*` ones. Not in `SelectViewTemplate()` itself: the start, the tabs, the configuration and plug-ins call it too. Alt + mouse wheel stays silent: it passes through the tree on the way to other views, and a message would stop the turning.
2. **The panel leaves a tree:** `CFilesWindow::TreeSyncTemplate()` (`src/fileswnt.cpp`) is the one place where a shown tree gives way to *Detailed* (`!Is(ptDisk) && ViewTemplate == treeTemplate`). A flag set there is shown by the information line the way `TreeRowNoteText()` (feature 454) shows its notes (`src/fileswn2.cpp`), and cleared by the first change of the focus or the selection made by the user. The focus set by the listing itself must not clear it. With the information line switched off nothing is shown; that is accepted.
3. New strings: the two-stage `.slt` refresh by the run itself (stop-rules 2.13).

## Notes

Severity 4: a function seems not to work and nothing says why; the other views work.

This replaces the sentence "Alt+1 there shows no error" of the spec of 454; the rest of its FR-003 stays.

Related in the history: 454 (the tree), 562 and 563 (the phone panel).

## Log

- 2026-12-28 — created (source manual)
- 2026-12-28 — moved to Next position 1
- 2026-12-28 — edited Decisions
- 2026-12-28 — edited Approach
- 2026-12-28 — edited Notes
- 2026-12-28 — edited Expected
- 2026-12-28 — added to Decisions
- 2026-12-28 — edited Approach
- 2026-12-28 — verified at 9d00d893e: reproduced with a probe on the Debug build: no box and no note in a ZIP archive and in the Registry, 17 of 42 rows fail
- 2026-12-28 — run started, feature 565
