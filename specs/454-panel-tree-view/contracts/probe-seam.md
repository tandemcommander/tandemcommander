# Contract: the Tree view probe seam (Debug builds only)

The GUI probe `probe/tree454_probe.ps1` runs on the hidden desktop, where there is no keyboard state
and no real mouse. It drives and reads the tree through one registered window message. The seam is
compiled only in Debug builds (`#ifdef _DEBUG` in `src/fileswnt.cpp`, `CFilesWindow::TreeProbeMessage`);
a Release build has no handler and the message does nothing.

## Message

`RegisterWindowMessageW(L"TandemCommander.TreeProbe454")`, sent (`SendMessage`) to a panel's window
(`CFilesWindow::HWindow`).

| wParam | lParam | Effect |
|--------|--------|--------|
| 0 | - | Appends the panel's state to the file named by the environment variable `TC_PROBE_TREE_DUMP` (UTF-8, CRLF). Nothing when the variable is unset or too long. |
| 1 | `LOWORD` virtual key, `HIWORD` bits: 1 Shift, 2 Ctrl, 4 Alt | Calls the tree's key handler `TreeOnKeyDown` as if the key were pressed with those modifiers. |
| 2 | display row | Focuses the item shown on that row (`TreeItemOfRow`, `SetCaretIndex`). |
| 3 | `LOWORD` display row, `HIWORD` bit 4 = Alt | A click on that folder row's expander (`TreeOnClick` at the chevron's x). |
| 4 | - | The first press of Shift, as `OnSysKeyDown` handles `VK_SHIFT` (sets the selection anchor). |
| 5 | Back list entry (2 = one step back) | `PathHistory->Execute(lParam, FALSE, panel)`, as an entry picked from the Back button's list (review 3). |
| 6 | - | Find's *Focus*: sends `WM_USER_FOCUSFILE` with the folder and the name the file named by the environment variable `TC_PROBE_FOCUS_FILE` holds as `folder|name` (UTF-8) (review 4). |
| 7 | - | A direct disk path change (`ChangePathToDisk`, as the directory history Alt+F12 or a plug-in's `ChangePanelPathToDisk`) to the folder of the same file's `folder|name` (the name, if any, focused) (review 6). |
| 8 | - | The program's own change notice (`PostChangeOnPathNotification`) for the folder of the same file; `folder|1` = with its subfolders (review 7). |
| 9 | count | The next `count` tree reads are stopped as by Esc in their wait window (no wait for the window; 0 disarms) (review 8). |
| 10 | - | A machine-readable dump to the same file (test phase after review 21, `tree454_lib.ps1`): TAB-separated lines `H` (path, focus row, selected count, quick filter, tab, tree active, view, tree wanted, tabs, quick search mode, row count, disk, current root), one `R` per row (row, depth, `D`/`F`, flags `F S E U -`, name), `E T U C X` (the tree's sets: expanded, retry, unreadable, cycles, user-expanded links), `M` (the root memory serialized, its count), `Q` (`_CrtCheckMemory`, CRT normal blocks and bytes), `G` (GDI, USER, handles), `END`; names and paths as uppercase hex of their UTF-8 bytes. |
| 11 | n | A barrier: appends `barrier n` to the same file (the test posts it and waits for the line: every message posted before it was handled). |

The message returns `TRUE` when handled.

Debug builds also make a subtree watch fail (`src/snooper.cpp`, `SnoopFindFirstChange`) while the file named by the environment variable `TC_PROBE_REFUSE_SUBTREE_WATCH` exists, as a file system that watches only one folder does; the panel must then keep its flat watch (review 3).

## Dump format (wParam 0)

```text
== panel=L|R path=<panel path> tmpl=<view template index> tree=<IsTreeActive> wanted=<TreeWanted> focus=<focused row> sel=<SelectedCount> top=<top row> snoopRec=<recursive watch> qf=<QFActive> indent=<indent px> tabs=<tab count> tab=<active tab> nameW=<Name column width px> boxW=<file box width px> narrowed=<NarrowedNameColumn>
   root=<CurrentRoot> expanded=<count> memory=<remembered roots>
   info=<the information line's text>
row <r> item=<i> d=<depth> D|F <relative name>[ [F]][ [S]][ [E]][ [U]][ [-]] pfx=<prefix width px>
...
   memory=<serialized memory, field separator shown as '>'>
```

Markers: `[F]` focused, `[S]` selected, `[E]` expanded, `[U]` cannot be listed (unreadable, cycle or
too deep), `[-]` a folder known to have nothing to expand.

## Rules

- The seam only reads state or calls the same handlers a key or a click calls; it adds no behaviour.
- The probe also uses the existing seams of earlier features (WM_COMMAND for commands, dialog
  enumeration). Registry: the probe backs up the configuration key, restores it at the end and
  compares SHA-256 before and after (`Registry: restored; identical=True`).
