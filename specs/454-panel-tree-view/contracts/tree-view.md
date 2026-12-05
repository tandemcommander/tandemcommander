# Contract: a panel in Tree mode (454)

This is the core behaviour that code outside the tree relies on: plug-ins, the command engine and
the persistence code. No plug-in interface changes: `spl_*.h` is untouched and
`LAST_VERSION_OF_SALAMANDER` stays 111.

## C1 Activation

- Template index 0 is "Tree".
- `SelectViewTemplate(0)` succeeds only for a disk panel.
- For an archive or plug-in FS it selects Detailed and remembers the choice (`TreeWanted`).
  Returning to disk shows the tree again.
- `CSalamanderView::SetViewMode(VIEW_MODE_TREE, …)` from a plug-in is refused: the mode is left
  unchanged and a `TRACE_I` is written.
- `GetViewMode()` reports `VIEW_MODE_TREE` only while a disk tree is shown. Plug-ins never get
  that mode for their own file systems or archives.

## C2 Items

- `GetPanelPath` returns the root.
- `GetPanelFocusedItem` / `GetPanelSelectedItem` / `GetPanelItem` return `CFileData` whose
  `Name` is relative to the root. `path + "\" + Name` is therefore the item's full path.
- A plug-in that shows `Name` shows the relative path.
- The selection always lies in one folder (FR-032).

## C3 Commands

Every command that builds "panel path + `Name`" reaches the item shown. Commands that need one
parent folder and child names use the selection's folder (`TreeScope`). Those are the shell
context menu, the clipboard, drag-out, pack, the copy/move target name, rename and quick rename.

New items go to the target folder (FR-033):
- the focused folder;
- else the focused file's folder;
- else the root.

This applies to F7, Shift+F4, paste, a drop on empty space, and the other panel copying into a
tree panel.

Compare directories is disabled while either panel shows a tree.

## C4 Persistence

Old builds:
- `View` never holds 0 on disk, so 0.4.0 reads a template it knows.
- `Tree` and `Tree State` are new values that 0.4.0 ignores.

Privacy:
- `Tree State` exists only while *Save history* is on.
- *Clear History* deletes it from the registry and from memory, for both panels and all tabs.

## C5 Quick search

- Searching in Tree keeps a match's ancestors visible.
- Rule 244 holds: the tree calls `QFSuspend` / `QFResume` around every change to
  `Dirs` / `Files`.
