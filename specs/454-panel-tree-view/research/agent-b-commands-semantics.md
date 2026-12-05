# 454 panel tree view - research B: commands, operations and data safety

Analyst B. Scope: how the panel's commands depend on "one directory", what each command must
mean when the visible rows come from many folders, and where a wrong path could delete or
overwrite the wrong file. Code was read at `151a37c5` (branch `454-panel-tree-view`); nothing
was built or run. Every claim about behaviour is a reading of the code. Nothing here was
measured, so each one needs a probe before anyone relies on it (CLAUDE.md *Measure first*).

## 1. Summary

- **The panel contract is "one folder".** Nearly every command reads three things: the panel
  path `GetPath()`, the arrays `Dirs`/`Files`, and an index space (`GetCaretIndex()` /
  `GetSelItems()`) where `index < Dirs->Count` means "folder" and `Dirs->At(0).Name == ".."` is
  the up-dir. The command then joins `GetPath() + "\" + f->Name`. A grep counts about 360
  `GetPath()` call sites in the core. The heaviest files are `shellsup.cpp` (42),
  `fileswn2.cpp` (41), `fileswn3.cpp` (32), `fileswn7.cpp` (30) and `fileswn8.cpp` (28).
- **The main data-loss risk:** if tree rows from sub-folders reach those sites while
  `GetPath()` is the tree root, `GetPath()+Name` points at a *different existing file* whenever
  a file with the same name sits at the root. Examples are `README.md`, `Makefile` and
  `index.ts`. Delete would remove the root's file (`BuildScriptMain`, `fileswn6.cpp:1578`,
  `:1712`), and so would the Recycle Bin route (`fileswn8.cpp:93`). Rename would rename it
  (`fileswn5.cpp:2221-2261`), and so would the Renamer plug-in (`renamer/rendlg.cpp:1150-1169`).
- **Name-keyed helpers are a second class of risk.** `UnselectItemWithName`
  (`fileswn0.cpp:1419`) and `Reselect`/`StoreSelection` (`fileswn1.cpp:2286-2327`) find items
  by name. So does the `NextFocusName` focus restoration. A tree shows the same name many
  times, and feature 163 already recorded the consequence: a temporarily selected item that
  stays selected is deleted by the next command.
- **A cross-folder engine already exists in the drop / paste route.** `BuildScriptMain2`
  (`fileswn6.cpp:847`, loop at `:1006-1030`) takes a list of full names and recomputes the
  source folder for each item. The Find window already does multi-folder drag, context menu
  and delete with a *common prefix* plus relative names (`finddlg2.cpp:1270`, `:1408-1470`,
  `:130-211`). The panel engine (`FilesAction` -> `BuildScriptMain`) supports one source path
  only.
- **Recommendation for v1:**
  1. Disk paths only.
  2. Selection is confined to one folder.
  3. Every command runs against a *command-time classic projection* of that one folder: path =
     the folder, `Dirs`/`Files` = its listing, indexes and selection within it. This is the
     pattern feature 244 already uses for quick search.
  4. A fail-closed guard at each engine entry refuses to run in tree mode without that
     projection.
  5. Cross-folder selection comes later, through the `BuildScriptMain2` / common-prefix route,
     with collision and ancestor rules.

## 2. How commands depend on "one directory" today

| Dependency | Where (examples) | Meaning today |
|---|---|---|
| `GetPath()` is the folder of every item | `FilesAction` `fileswn8.cpp:318-319` ("the source is always the current directory"), `BuildScriptMain` `fileswn6.cpp:1578`, `Execute` `fileswn2.cpp:146-178`, `ViewFile` `fileswn5.cpp:746`, `EditFile` `fileswn5.cpp:1309`, `RenameFileInternal` `fileswn5.cpp:2221-2231`, `DeleteThroughRecycleBin` `fileswn8.cpp:93`, `ShellAction` `shellsup.cpp:1843,1905,2011,2174`, `GetCurrentDir` (drop) `shellsup.cpp:489-512,534-541` | item path = panel path + name |
| index space = `Dirs` then `Files` | `FilesAction` `fileswn8.cpp:353-360,553-571`, `GetPanelFocusedItem` `zip.cpp:1178-1184`, `GetNextFileFromPanel` `mainwnd4.cpp:477-498`, `CopyFocusedNameToClipboard` `fileswn9.cpp:2127-2167` | `i < Dirs->Count` = folder; caret index indexes the arrays directly |
| `..` is row 0 | `FilesAction` `fileswn8.cpp:331-335`, `ShellAction` `shellsup.cpp:1395-1399`, `CtrlPageUpOrBackspace` `fileswn0.cpp:836-845`, `GetPanelSelection` `zip.cpp:1254-1256` | up-dir detection |
| name-keyed identity | `UnselectItemWithName` `fileswn0.cpp:1419-1452`, `StoreSelection`/`Reselect` `fileswn1.cpp:2286-2327`, `StoreGlobalSelection` `fileswn1.cpp:2133`, viewer next/prev `fileswnb.cpp:1229-1258`, `NextFocusName` (`fileswn8.cpp:1415-1418`, `fileswn5.cpp:2012-2170`) | a name is unique within the panel |
| plug-in view of the panel | `GetPanelPath` `zip.cpp:1011`, `GetPanelFocusedItem`/`GetPanelSelectedItem`/`GetPanelItem` `zip.cpp:1167-1290`, `SelectPanelItem` (pointer range of `Dirs`/`Files`) `zip.cpp:1292-1324` | plug-ins join panel path + `CFileData::Name` themselves |
| enumerators | `CPanelTmpEnumData` (`fileswnd.h:1930-1950`, `Indexes`, `Dirs`, `Files`, `WorkPath`) and `_PanelSalEnumSelection` `fileswn7.cpp:77-130` | pack, move into archive, link scan |

Three ways to give these consumers a consistent view in tree mode:

- **P1, display projection.** `Dirs`/`Files` hold every visible row at every depth, and
  `GetPath()` = root. The arrays look valid and nothing crashes, but every `GetPath()+Name` is
  wrong for nested rows. This is the dangerous configuration: it fails silently. It is only
  acceptable if `CFileData` gains a per-item folder and *all* roughly 360 sites and every
  plug-in are converted. **Reject.**
- **P3, relative names.** `CFileData::Name` = a path relative to the root (`sub\foo.txt`).
  Source joins become correct, but target joins recreate sub-folders. `AlterFileName`, Change
  Case and `MakeValidFileName` would act on folder components. Renamer would compute new names
  that contain `\` and could move files between folders. **Reject.**
- **P2, command-time scope.** While a command runs, the panel presents a classic panel of
  *one* folder: the path, a non-owning `Dirs`/`Files` view of that folder's listing, the caret
  and selection mapped into it. Afterwards everything is restored. Every existing engine,
  safety check (098/099/103/107/155) and plug-in then works unchanged and is correct by
  construction. It follows the 244 precedent: `QFApply`/`QFSuspend`/`QFResume`, with
  `Dirs`/`Files` as non-owning views and write-back of per-copy state (`fileswn0.cpp:120-470`).
  **Recommended.**

Under P2 the scope must also cover the refresh and notification side:
`PostChangeOnPathNotification(GetPath(), TRUE)` (`fileswn8.cpp:1190`) and
`script->SetWorkPath1(GetPath(), TRUE)` (`fileswn8.cpp:1361-1371`) would name the scoped
folder. That is correct, because the tree must refresh that folder's node. `BeginStopRefresh`
/ `BeginSuspendMode` (`fileswn8.cpp:326-327`) keep the snooper from replacing listings
mid-command. The scope must never outlive one command; a nested message loop (a dialog) runs
inside it. CLAUDE.md 244 applies: code that replaces `Dirs`/`Files` calls `QFSuspend` /
`EndQuickSearch` first. A tree scope and a quick-search view must not be stacked without an
explicit order: end QF first, then open the scope.

**Defence in depth.** Enablers (`mainwnd1.cpp:3024-3060`) are checked only by the
`WM_COMMAND` dispatcher (`mainwnd3.cpp:4179-4188`). Other routes bypass them: keyboard
handling in the panel, drag & drop, plug-in menu items, and `CSalamanderGeneral` calls. Each
engine entry therefore needs a guard: `FilesAction`, `RenameFile`, `QuickRenameBegin`,
`DeleteThroughRecycleBin`, `ShellAction`, `CreateDir`, `EditNewFile`, `ChangeAttr`, `Convert`,
`Pack`, `Unpack`, `EmailFiles`, `GetNextFileFromPanel`, `GetCurrentDir` and the plug-in panel
getters. The guard is: *tree mode and no active scope -> refuse* (`TRACE_E`, no action). That
is the 098 fail-closed rule applied to "which folder?".

## 3. Command inventory and tree semantics

"CF" (context folder) below means: **the focused row itself if it is a folder, otherwise the
folder that lists the focused row.** This is the VS Code / JetBrains rule for "where new
things go". "Row folder" means the folder that lists a row.

### 3.1 Navigation

| Command | Today | Breaks in tree | Proposed |
|---|---|---|---|
| Enter on folder | `CtrlPageDnOrEnter` `fileswn0.cpp:812` -> `Execute` `fileswn2.cpp:59` -> change dir | would leave tree / re-root | **toggle expand/collapse** (VS Code). Re-rooting stays an explicit command (Ctrl+PgDn, see below) |
| Enter on file | `Execute` `fileswn2.cpp:131-178` (`GetPath()+file->Name`, `.lnk` resolution `:178-186`) | wrong file opened if names repeat | open the file's **full path** (row folder + name), under the scope |
| Enter on archive file | `Execute` -> `ChangePathToArchive` | panel leaves disk | v1: open the archive in the non-tree fallback mode (sec. 8); returning restores root + expansion (open question Q6) |
| Double-click | `OnLButtonDblclk` `fileswn9.cpp:1028` -> `Execute` | same as Enter | same as Enter (folder toggles, file opens). A click on the twisty toggles |
| Right / Left arrow | Ctrl+Left/Right scroll `fileswn0.cpp:2525-2553`; plain Left/Right move the caret in Brief | | Right = expand / go to the first child; Left = collapse / go to the parent row (VS Code, Explorer) |
| Backspace / Ctrl+PgUp | `CtrlPageUpOrBackspace` `fileswn0.cpp:836` executes row 0 `..` | no `..` row at depth > 0 | **focus the parent folder row**; on a top-level row, go "above the root" (see sec. 7) |
| Ctrl+PgDn on folder | `CtrlPageDnOrEnter` | | **re-root** the tree at the focused folder (the explicit "enter") |
| Ctrl+Shift+Left/Right (open in other panel) | `OpenFocusedInOtherPanel` `fileswn8.cpp:1628`, path built at `:1652-1686` (`GetGeneralPath` + name) | wrong folder for nested rows | full path of the focused row. This is the "tree left, contents right" use case |
| Alt+Enter (properties) | `CtrlPageDnOrEnter` `:815-818` -> `CM_PROPERTIES` | | under scope (sec. 3.6) |

### 3.2 View / edit / create

| Command | Today | Breaks | Proposed |
|---|---|---|---|
| F3 / Alt+F3 / view with | `ViewFile(NULL, ...)` joins `GetPath()` at `fileswn5.cpp:746-747` | wrong file shown | scope = row folder. Viewer next/prev (`WM_USER_ENUMFILENAMES` `fileswnb.cpp:1185-1258`) requires `LastFileName` to have prefix `GetPath()` and walks `Files`. Under the scope it walks the row folder's files. That is acceptable for v1; "next file in tree order" comes later |
| F4 / edit with | `EditFile` `fileswn5.cpp:1309-1310` | wrong file edited (a write risk: the editor saves the wrong file) | scope = row folder |
| Shift+F4 new file | `EditNewFile` `fileswn5.cpp:1519`, relative name resolved against `GetPath()` at `:1584` | created at the root | resolve against **CF**; the dialog must show CF |
| F7 make folder | `CreateDir` `fileswn5.cpp:2012`, relative name resolved via `SalGetFullName(..., GetPath(), ...)` `:2053-2054`. Dialog text is only `IDS_CREATEDIRECTORY_TEXT`, with no path shown | created at the root | **CF** (inside a focused folder, otherwise next to the focused file). The subject line must name CF in full, because the user cannot otherwise tell where it goes. Then expand the parent and focus the new row by **full path**, not `NextFocusName` (a name) |

### 3.3 File operations

| Command | Today | Breaks | Proposed (v1) |
|---|---|---|---|
| F5 copy | `CM_COPYFILES` `mainwnd3.cpp:4179` -> `FilesAction(atCopy, other)` `fileswn8.cpp:306`; script `COperations(..., GetPath(), path)` `:1210`; `BuildScriptMain` `fileswn6.cpp:1578,1712-1723` | source names joined to root | scope = the selection's single folder. Target = other panel's `GetGeneralPath` (`fileswn8.cpp:423`; tree as target: sec. 3.9) |
| F6 move / rename | same plus `ScanMoveSelectionForDirLinks` into archives `fileswn8.cpp:779`; `HasTheSameRootPath(GetPath(), path)` `:1229` | wrong source; the link scan would scan root-relative names | scope; the 099 scan gets the scoped folder (it takes `sourcePath` + `CPanelTmpEnumData` built from the scoped arrays) |
| F8 / Delete | `FilesAction(atDelete)`: recycle decision `MyGetDriveType(GetPath())` `fileswn8.cpp:501`; junction question builds `GetPath()+f->Name` `:584-590`; `DeleteThroughRecycleBin` `fileswn8.cpp:78-100` (`strcpy(path, GetPath())` `:93`) | **deletes a same-named file at the root** | scope; the confirmation must name the folder when it is not the root (text only; the existing `IDS_CONFIRM_DELETE` shows the name only, `fileswn8.cpp:622-626`) |
| Shift+F6 / F2 quick rename, rename dialog | `RenameFile` `fileswn5.cpp:2540`; `RenameFileInternal` `:2192`, `SalMoveFile(path, tgtPath)` `:2261` with both built from `GetPath()` `:2221-2231` | renames the root's twin | scope = row folder; the 103 same-file guard then works unchanged |
| Change case | `FilesAction(atChangeCase)` | same | scope |
| Occupied space (Alt+F10), Space size, Ctrl+Shift+... calc dir sizes | `FilesAction(atCountSize)`; `CalculateDirSizes` `fileswn6.cpp:3515`; Space: `fileswn0.cpp:1802` | sizes written to the wrong rows if indexes mix | scope; v1 may allow occupied space over a cross-folder selection later (read-only, harmless) |
| Change attributes | `ChangeAttr` `fileswn5.cpp:188`, `GetPath()` at `:252,599` | wrong files | scope |
| Convert | `Convert` `fileswn5.cpp:31`, `:151` | rewrites file content in the wrong files | scope |
| Pack (Alt+F5) / Unpack (Alt+F9) | `Pack` `fileswn7.cpp:1681`, `SetWorkPath(GetPath())` `:1787`, link scan `:1964`; `Unpack` `:2129` | names in the archive / wrong archive | scope |
| Email | `EmailFiles` `fileswn8.cpp:1493` | wrong attachments | scope |

The F5/F6/F8 dispatcher uses a *temporary selection by name*:
`SelectFocusedItemAndGetName` and then `UnselectItemWithName` (`mainwnd3.cpp:4199-4277`,
`fileswn0.cpp:1392-1452`). In a tree this unselects the **first** row with that name in display
order, so the focused row can stay selected. Feature 163 recorded exactly this: "the next
command (Delete) acted on it while the focus was elsewhere". Under P2 the helper sees only one
folder, where names are unique (or byte-unique in case-sensitive folders), so the defect cannot
occur. Without P2 it must become index- or pointer-based.

### 3.4 Selection (Insert, Space, + - *, Ctrl+A, mouse)

The `Selected` bit lives in each `CFileData` (`fileswn0.cpp:1316-1321`), so a tree whose
folder nodes own their listings carries selection per item naturally. The commands that build
selections are:

- Insert / Space: `SelectFocusedIndex` `fileswn0.cpp:1057`.
- Mask (+ / -): `SelectUnselect` `fileswn1.cpp:1998`.
- Invert (*): `InvertSelection` `fileswn1.cpp:2051`.
- Select all: `CM_ACTIVESELECTALL` `mainwnd3.cpp:4622`.
- Range: `SetSelRange` `fileswn0.cpp:1455`.
- Drag box: `DrawDragBox` `fileswn0.cpp:1116`.

All of them index the arrays. The selection model is discussed in section 6. For v1, every
selection command works within **the focused row's folder**, and one rule holds: *selecting in
another folder clears the previous folder's selection*. Mask selection, Ctrl+A and `*` act on
the focused row's folder (its direct children). A Shift-range or drag-box that crosses a folder
boundary is clipped to the anchor's folder.

**Collapsing a folder that holds selected rows clears that selection.** CLAUDE.md 244 states
"commands act only on what is shown". A hidden selected item acted upon is the class the 244
review found ("hidden selected items would be extracted"). Rule: *an operation never acts on a
row that is not visible.*

Store / Restore selection (`StoreSelection`/`Reselect`, name-keyed) and global selection
(`StoreGlobalSelection`) stay per folder under the scope. A `Reselect` over all visible rows
would select every same-named file in the tree, so it must never run across the tree.

### 3.5 Clipboard

| Command | Today | Proposed |
|---|---|---|
| Ctrl+C / Ctrl+X | `ShellAction(saCopyToClipboard / cut)`, `CreateIDataObject(panel->GetPath(), names)` `shellsup.cpp:2011`; long-path variant `PlaceLongPathSelectionOnClipboard` `shellsup.cpp:830-832` | scope. Cross-folder later via the Find route (common prefix + relative names) |
| Ctrl+V | `ClipboardPaste` -> `DoCopyMove(..., pastePath ? pastePath : GetPath())` `fileswn9.cpp:177`; fallback `ClipboardPastePath` (change dir to a path on the clipboard) | paste into **CF** (VS Code); `ClipboardPastePath` = reveal / re-root (sec. 7) |
| Copy full name / name / UNC | `CopyFocusedNameToClipboard` `fileswn9.cpp:2123` (`GetGeneralPath` + name `:2159-2163`) | full name = the row's real full path; "name" = the name only |
| Copy current path | `CopyCurrentPathToClipboard` `fileswn9.cpp:2198` | the root (= directory line) |

### 3.6 Drag & drop, shell context menu, properties

- **Drag out of the tree:** `ShellAction(saLeftDragFiles)` builds the data object from
  `panel->GetPath()` plus selected names (`shellsup.cpp:2011`). v1 uses the scope (one folder).
  Later, the Find precedent applies: `GetCommonPrefixPath` + relative names
  (`finddlg2.cpp:1270-1300`, `:1408-1450`). `GetItemIdListForFileName` falls back to
  `ParseDisplayName` for a relative name (`shellib.cpp:1594-1631`), which yields a multi-level
  PIDL. The Find window relies on `GetUIObjectOf` accepting such PIDLs. This must be measured
  before the tree relies on it.
- **Drop into the tree:** `GetCurrentDir` (`shellsup.cpp:271`) computes the drop target. A
  folder row gives `GetPath() + "\" + Dirs->At(index).Name` (`:488-512`). A file row gives
  `GetPath()+name` and resolves `.lnk`/exe (`:516-560`). The "drop on itself" branch returns
  `panel->GetPath()` (`:461-475`, `:520-531`).
  - In a tree a nested folder row would give **root\name**. If a same-named folder exists at
    the root (`src` vs `lib\src`), the files land there: a wrong target. If no such folder
    exists, the target is a path that does not exist.
  - Proposal: folder row -> that folder's full path. File row -> an exe/`.lnk` drop target as
    today with the full path, otherwise the row folder (VS Code). Empty area -> root.
  - Drop on a selected or focused row of the same panel (the "itself" branch) -> the **row
    folder**, not `GetPath()`.
  - Moving a folder onto its own descendant inside the tree is refused by the identity-based
    `DirTargetIsSource107` (`fileswn6.cpp:211-250`), provided the source path is right.
- **Shell context menu:** `CreateIContextMenu2(panel->GetPath(), count, names)`
  (`shellsup.cpp:1843,1905,2174`). It is bound to one `IShellFolder`, so v1 uses the scope.
  The background menu (`CM_DIRMENU`, `shellsup.cpp:2132,2152`) = CF. `ici.lpDirectory`
  (`:1863,1918,2482,2501`) = row folder.
- **Properties (Alt+Enter):** shell action under the scope.

### 3.7 Find, Compare, user menu, command line

- **Find (Alt+F7):** `FindFile` -> `OpenFindDialog(..., GetPath())` (`fileswn5.cpp:700`).
  Default "look in" = the **root** (find in the project). "Focus file" from the results
  reveals the file in the tree when it is under the root; otherwise it re-roots (sec. 7).
- **Compare directories:** `CMainWindow::CompareDirectories` (`mainwnd5.cpp:1323`) compares
  the two panels' `Dirs`/`Files` by name and *selects* differences. A multi-level listing has
  no meaning there, and selections it creates would break the one-folder rule. **Disabled in
  tree mode in v1.** There is no Synchronize command in the core; `mainwnd3.cpp` has no
  `CM_SYNC*`.
- **User menu / macros:** `GetNextFileFromPanel` (`mainwnd4.cpp:446`) already returns
  **(path, name) per item**: `SalUMCopyWhole(GetPath(), path)` `:472,496`. The expanders work on
  the full name (`ExecuteExpFullName` `execute.cpp:700`, `ExecuteExpFullPath` `:798`,
  `$(ListOfSelectedFullNames)` `:1541`). The Find window feeds the same interface with
  per-file paths (`finddlg1.cpp:2835-2870`). So the user menu already supports items from
  different folders. Under the scope, path = the row folder. `$(FullPathInactive)` /
  `$(FullPathLeft|Right)` (`mainwnd3.cpp:3158`) = the panel path (root) of a tree panel. This
  matches the directory line, but it is open question Q4.
- **Command line:** commands start with cwd = `GetActivePanel()->GetPath()`
  (`editwnd.cpp:551-554`). Ctrl+Enter inserts the focused **name**. In a tree, typing
  `del <Ctrl+Enter>` on a nested row deletes `root\<name>`. This is the same top risk through
  a different door. Proposal: cwd stays the root (it is what the prompt and directory line
  show), and Ctrl+Enter inserts the **root-relative path** (quoted) of a nested row. That is
  correct in that cwd and reads naturally. Ctrl+Shift+Enter inserts the full path.

### 3.8 Plug-ins

Several shipped plug-ins join `GetPanelPath` with selected or focused item names:

- Renamer: `renamer/rendlg.cpp:1150-1169`.
- Checksum: `checksum/dialogs.cpp:2423-2425`.
- File Comparator: `filecomp/filecomp.cpp:774-870`.
- Git client: `gitclient/gitclient.cpp:279-302`.
- ZIP: `zip/main.cpp:597-633`.
- 7-Zip: `7zip/7zip.cpp:1516-1539`.

Third-party plug-ins do the same, and the ABI is append-only. Renamer on a nested selection
would **rename the root's twins**. Under P2 the plug-in getters see the scoped folder, so this
is safe. Without a scope they must refuse: `GetPanelPath` returns FALSE and the item getters
return NULL in tree mode. Plug-ins already handle NULL.

`CSalamanderView::GetViewMode` (`salamdr4.cpp:1708`) would report `VIEW_MODE_TREE`
(`spl_com.h:428`), a value no plug-in has seen before. Under the fallback (sec. 8) plug-ins on
their own paths never see it. On disk, menu-extension plug-ins only read it.
`CSalamanderView::SetViewMode(VIEW_MODE_TREE)` maps to template 0 (`salamdr4.cpp:1720`).
`SelectViewTemplate(0)` returns FALSE today (`fileswn2.cpp:1128`). It must keep refusing on
plug-in paths.

### 3.9 The other panel as target

`FilesAction` takes the target from `target->GetGeneralPath()` (`fileswn8.cpp:423`). The drop
route takes it from `GetCurrentDir`. When the *target* panel is a tree:

- **Option T1:** target = its root (= its directory line, unchanged code, predictable).
- **Option T2:** target = its CF (useful for project work, but it moves with the inactive
  cursor, which the user may not notice).

The copy dialog shows the target in both cases. **Recommend T1 for v1.** To target a sub-folder
the user drags onto its row, which is explicit. T2 can be added later as an option.
"Same path in other panel" (`ChangePathToOtherPanelPath` `fileswn8.cpp:1722`) uses the root.

## 4. Sites that build "panel path + name" (the data-loss list)

Each of these turns into a wrong target the moment a nested row reaches it without a scope.
Deletes and writes are marked **bold**.

1. **`BuildScriptMain` `fileswn6.cpp:1578` (`strcpy(sourcePath, GetPath())`) + `BuildName(sourcePath, oneFile->Name)` `:1712,1723`**: delete, move, copy, change case.
2. **`DeleteThroughRecycleBin` `fileswn8.cpp:87-100`**: recycle.
3. **`FilesAction` junction question `fileswn8.cpp:584-590`**: decides "delete link" vs content.
4. **`RenameFileInternal` `fileswn5.cpp:2221-2261`**: `SalMoveFile`.
5. **`ChangeAttr` `fileswn5.cpp:252`, `:599`; `Convert` `:151`**: attribute and content rewrite.
6. **`EditFile` `fileswn5.cpp:1309`**: editor saves.
7. **Pack with delete-after `fileswn7.cpp:1787`, `:1964`**; move into an archive `fileswn8.cpp:759-857`, `:992-1082` (`SetWorkPath(GetPath())`).
8. **`GetCurrentDir` drop target `shellsup.cpp:488-541`**: wrong destination for moves.
9. **`ShellAction` `shellsup.cpp:1843,1905,2011,2174`**: shell verbs including Delete from the context menu.
10. **`GetNextFileFromPanel` `mainwnd4.cpp:472,496`**: user-menu commands, which may be `del`.
11. **Command line cwd `editwnd.cpp:554`** + Ctrl+Enter name insertion.
12. **Plug-in getters `zip.cpp:1011-1290`**: Renamer, Checksum, ...
13. `Execute` `fileswn2.cpp:146-178` (open) and `ViewFile` `fileswn5.cpp:746` (read-only, wrong file shown).
14. `CopyFocusedNameToClipboard` `fileswn9.cpp:2159` and `OpenFocusedInOtherPanel` `fileswn8.cpp:1652-1686`. These produce a wrong path that the user then acts on.

Name-keyed helpers that pick the wrong row when names repeat:

- **`UnselectItemWithName` `fileswn0.cpp:1419`**.
- **`Reselect` `fileswn1.cpp:2311`**.
- `NextFocusName` / `suggestedFocusName` refresh focus.
- The viewer enumeration's name re-find `fileswnb.cpp:1249`.
- `SelectPanelItem` (pointer range, `zip.cpp:1306-1320`). This one fails safe with `TRACE_E`.

## 5. CLAUDE.md safety rules and the tree

- **098, fail-closed "safe to delete?":** the new decision is "which folder does this row
  belong to?". When it is unknown, for example a scope that cannot be built (low memory, or a
  node whose listing was replaced mid-command), the command refuses. It never falls back to
  `GetPath()`. Tree expansion of a junction shows the target's content, as entering it in a
  classic panel does. A folder reached through a link inside the tree is still a link to the
  098/099 scans, because they run on the scoped folder's real entries.
- **099, `ScanMoveSelectionForDirLinks`:** every move route into an archive or plug-in file
  system from a tree calls it with the **scoped folder** as `sourcePath` and the scoped
  `CPanelTmpEnumData`. This covers F6, drag & drop and cut + paste (`fileswna.cpp:669-678`
  uses `data->Data->SrcPath`, which must be the row folder). A later cross-folder move must run
  the scan **per source folder** and treat any "1" as a stop for the whole operation.
- **103/106/107/155, same-file by identity:** the existing guards (`DirTargetIsSource107`
  `fileswn6.cpp:211`, `salsamefile.h`) protect the tree only when the source path is right,
  which is why P2 matters. New tree decisions must also use identity, not names. Examples:
  "is the drop folder the row's own folder?" and "is this the same node after refresh?". The
  same goes for "is this path under the root?" (for reveal versus re-root), which uses
  `SalPathHasPrefixOrdinalCI` (092) and not `strnicmp`.
- **244, quick-search views:** `Dirs`/`Files` may be non-owning views. Tree code that replaces,
  sorts or releases them, including opening a command scope, calls `QFSuspend` /
  `EndQuickSearch` first. A path change, including re-root, ends the search before
  `RefreshPathHistoryData`.
- **163, temporary selection by name:** described in sections 3.3 and 4.
- **Paths are never cut (097/098/101):** tree full paths are built in `CSalPathBuf` /
  `SAL_MAX_PATH_UTF8`. A row whose full path does not fit is refused (`IDS_TOOLONGPATH`) and
  never shortened. Deep trees reach long paths quickly.

## 6. Selection model

- **(a) Selection only within one folder.** Selecting in folder B clears folder A. Every
  command has exactly one source folder, P2 works unchanged, ancestor/descendant overlap is
  impossible, plug-ins stay correct, and the name-keyed helpers stay correct. The cost is
  that "select all `*.tmp` in the project and delete" is not possible in the tree. Find covers
  that today.
- **(b) Cross-folder selection, operations grouped per source folder.** The engine pieces
  exist:
  - Copy and move: `BuildScriptMain2` takes full names (`fileswn6.cpp:1006-1030`).
  - Delete: Find uses `SHFileOperationW` with full paths (`finddlg2.cpp:168-185`).
  - Shell, drag and clipboard: the common-prefix route.
  - User menu: per-item path.

  New rules are needed:
  1. **Ancestor + descendant both selected:** drop descendants (or refuse). Otherwise Move
     moves `A` then fails on `A\x`, or the reverse order moves `x` out of `A` first.
  2. **Flat target collisions:** `BuildScriptMain2` copies everything into one `targetDir`.
     Two `README.md` from different folders collide. On **Move**, the second overwrite (after
     "Yes to all", or with overwrite confirmation off) **destroys the first file**: it was
     already moved (source deleted) and is then overwritten. Preserving paths relative to the
     root (`target\src\README.md`) avoids this. That is a different meaning from today's F5,
     so it is a maintainer decision.
  3. Recycle per folder (the drive type may differ per folder: `MyGetDriveType(GetPath())`
     `fileswn8.cpp:501`).
  4. The 099 scan per folder.
  5. One confirmation that lists folders.
  6. Plug-in getters cannot represent the selection: refuse.
- **(c) Cross-folder selection allowed, but every mutating command requires one folder** and
  refuses otherwise ("Select items of one folder"). Read-only commands (occupied space, copy
  names, user menu) may span. Selection UI is simpler for users, but refusals are more
  frequent.

**Recommendation:** use (a) for v1. Then (c) as a stepping stone, then (b) for copy and
delete. Move would come last, with path-preserving targets and the collision rule.

## 7. Root and navigation

- **The panel path is the root.** `GetPath()` = the root. The directory line
  (`DirectoryLineSetText` `fileswn1.cpp:1895`), path history (`PathHistory->AddPath`
  `:1917`), the snooper, `Copy current path` and the other-panel target all keep meaning "the
  root". Expanding or collapsing never changes the panel path and never adds history. The
  focused row's relative path belongs in the info / status line.
- **Change-dir events while in tree mode:** this covers Shift+F7 / typed path, history
  back/forward, hot paths Ctrl+0..9 (`GotoHotPath` `fileswn1.cpp:2469`), drive change, `cd` in
  the command line, Find's "focus file", `ClipboardPastePath`, and a directory-line component
  click. All of them end in `ChangePathToDisk` (`fileswn2.cpp:1824`).
  - **Target under the root:** reveal. Expand the ancestors and focus the target; no re-root.
  - **Target elsewhere:** re-root at the target (= a classic path change, history entry).
  - The prefix test uses `SalPathHasPrefixOrdinalCI` and whole components (`C:\proj` is not a
    prefix of `C:\project2`).
- **Above the root:** Backspace on a top-level row, or Ctrl+PgUp, means "go up". Options:
  - **U1:** re-root at the parent, keep the old root expanded, and focus it. This is the
    classic `..`.
  - **U2:** do nothing / beep when the root is a pinned project root (open question Q2).

  Recommend U1 for an unpinned root and U2 for a pinned one.
- **Double-click / Enter on a folder:** toggles expansion, never re-roots. Re-root is
  Ctrl+PgDn on a folder or a context command "Set as tree root".
- **Go to root (Ctrl+\, `GotoRoot` `fileswn1.cpp:2422`):** focus the first row. A second press
  re-roots at the drive root (open question Q2).
- **The root per panel:** panel tabs store a view template per tab (`paneltabs.cpp:346-378`),
  and the root and expansion state should be stored per tab as well (Q3).

## 8. Archives and plug-in file systems

Today there is no per-location availability of view modes. `IsViewTemplateValid` only rejects
template 0 and empty names (`fileswn2.cpp:1110-1118`). Thumbnails are simply not read off disk
(`fileswn3.cpp:110-116`). Plug-ins can force a mode with `SetViewMode`, and the change
persists after leaving the plug-in path (`spl_com.h:555-571`; FTP, Folders and Registry force
Detailed: `ftp/fs3.cpp:1235`, `folders/fs1.cpp:546`, `regedt/fs4.cpp:261`).

**Recommendation for v1:** tree mode is available on `ptDisk` only. On `ptZIPArchive` and
`ptPluginFS` the panel shows an **effective** mode (Detailed, or the last non-tree template)
while the panel keeps "Tree" as its chosen template. Returning to a disk path restores the
tree with its root and expansion state. Reasons:

- Archive operations use `GetZIPPath()` + names (`UnpackZIPArchive` `fileswn7.cpp:407`,
  `DeleteFromZIPArchive` `:853`, `_PanelSalEnumSelection` `ZIPPath`).
- Plug-in file system operations are bound to the plug-in's *current path*
  (`PluginFSFilesAction` `fileswna.cpp:20`). Expanding a node would need
  `ChangePath`/`ListCurrentPath` on the file system object, which changes its current path. No
  scope can be built without plug-in cooperation.

An archive is cheap to show as a tree, because `CSalamanderDirectory` holds the whole archive.
A read-only archive tree is a good v2 candidate.

`IsViewTemplateValid` / `SelectViewTemplate` / `CSalamanderView::SetViewMode` must become
location-aware, so that Alt+1 in an archive keeps the effective mode and shows no error, and a
plug-in calling `SetViewMode(VIEW_MODE_TREE)` is refused. Network paths (UNC), WSL and the
Network root are `ptDisk`. A tree there works, but it is slow and needs asynchronous expansion
(another analyst's area). The snooper watches one folder without its subtree
(`FindFirstChangeNotificationW(..., FALSE, ...)` `snooper.cpp:587`), so expanded nodes go
stale. A stale row is a refused operation, not a wrong target, as long as identity is by full
path.

## 9. Ranked data-loss / wrong-target risks

1. **Root path + nested name in delete or move** (`BuildScriptMain`,
   `DeleteThroughRecycleBin`, junction question): permanent loss of an unrelated same-named
   file. *Mitigation:* P2 scope plus a fail-closed guard at the entry.
2. **Command line / user menu with root cwd + bare name** (`editwnd.cpp:554`,
   `mainwnd4.cpp:472`): `del`, `git rm` and similar hit the root's twin. *Mitigation:* insert
   root-relative paths; per-item path in the user menu.
3. **Name-keyed temporary unselect / reselect** (`fileswn0.cpp:1419`, `fileswn1.cpp:2311`):
   the focused or same-named rows stay selected and the next Delete takes them (the 163
   class). *Mitigation:* one-folder scope; index or pointer identity.
4. **Cross-folder Move into a flat target** (a later version): the second same-named file
   overwrites the first moved one. *Mitigation:* path-preserving target or refusal.
5. **Hidden selected rows in collapsed folders:** deleted unseen (the 244 class).
   *Mitigation:* collapse clears; operate only on visible rows.
6. **Drop on a nested folder row resolved as root\name** (`shellsup.cpp:488-512`): files moved
   into the wrong folder. *Mitigation:* full path per row.
7. **Plug-ins (Renamer, Checksum, third-party) joining `GetPanelPath` + name:** wrong renames.
   *Mitigation:* scoped getters, or refuse in tree mode.
8. **Rename / quick rename of the root's twin** (`fileswn5.cpp:2221-2261`). *Mitigation:* scope.
9. **Ancestor + descendant both selected** (a later version): partial moves.
   *Mitigation:* normalise.
10. **Editor writes to the wrong file** (F4, `fileswn5.cpp:1309`). *Mitigation:* scope.
11. **Index-space confusion** if the display row index is ever used as a `Dirs`/`Files` index
    (P1): any command on any row. *Mitigation:* never let a tree row index reach
    `GetCaretIndex()` consumers outside a scope.
12. **Ambiguous target when the other panel is a tree** (T2 cursor drift): a copy lands in an
    unnoticed folder. *Mitigation:* T1 (root) and the dialog shows it.

## 10. Recommended v1 command semantics

| Key / command | v1 in tree mode |
|---|---|
| Enter / double-click on folder | toggle expand |
| Enter / double-click on file | open the row's full path (scope) |
| Enter on archive | open in fallback mode, return restores tree (Q6) |
| Right / Left | expand / first child; collapse / parent row |
| Backspace, Ctrl+PgUp | parent row; on a top-level row, up above the root (U1/U2, Q2) |
| Ctrl+PgDn on folder | re-root there |
| F3 / F4 | row folder scope |
| Shift+F4, F7, Ctrl+V | into CF; the dialog names CF |
| F5 / F6 / F8 / Del / Shift+Del | selection of one folder (scope); otherwise the focused row |
| Shift+F6, F2 | row folder scope |
| Insert, Space, +, -, *, Ctrl+A, Shift-range, drag box | within the focused row's folder; another folder clears; collapse clears |
| Ctrl+C / Ctrl+X, drag out, context menu, Alt+Enter | scope (one folder) |
| Drop on folder row / file row / empty area | that folder / row folder (exe and `.lnk` as today) / root |
| Alt+F5 / Alt+F9, attributes, convert, change case, email, occupied space | scope |
| Alt+F7 Find | look in = root; "focus" = reveal |
| Compare directories | disabled |
| User menu | per-item path = row folder; `$(FullPath...)` of a tree panel = root |
| Command line | cwd = root; Ctrl+Enter inserts the root-relative path |
| Copy full name / path | real full path / root |
| Other panel as target | its root (T1) |
| Go to path / history / hot path | reveal under the root, otherwise re-root |
| Archives / plug-in file systems | tree not available, effective Detailed |
| Plug-in getters | scoped folder during a command; otherwise the focused row's folder with only its own items (never root + nested names) |

Pure rules belong in a header under `src/common/` with `saltests` checks (CLAUDE.md working
method). Candidates:

- the CF rule;
- "one folder?" for a selection;
- reveal versus re-root (the prefix by components);
- clipping a range to the anchor's folder;
- normalising ancestor and descendant (later).

## 11. Open questions for the maintainer

- **Q1, selection model:** is one-folder selection (a) acceptable for v1? Or is cross-folder
  selection ("select `*.log` across the project and delete") a must? If the latter, what
  should F5/F6 do with several source folders: a flat target (collision risk on Move) or
  paths kept relative to the root?
- **Q2, the root:** is the root a *pinned project root*, a persistent per-panel setting that
  Backspace cannot leave, or is it simply the panel path, where Backspace above it re-roots as
  `..` does today? Which wins when Alt+1 is pressed: the current panel path or the stored
  root?
- **Q3, persistence:** should the root and expanded nodes be stored per panel or per tab
  (`paneltabs.cpp`), and kept across restarts?
- **Q4, where things go:** for F7 / Shift+F4 / paste, is CF = "inside the focused folder"
  (VS Code) or "next to the focused item" (the classic file-manager habit)? When the other
  panel is a tree, is the target its root (T1) or its focused folder (T2)?
- **Q5, Enter on a folder:** expand (VS Code) or enter / re-root (classic Salamander)?
  Ctrl+PgDn is proposed for the other one.
- **Q6, archives:** should an archive opened from the tree leave the tree (fallback mode) or
  open in the other panel? Should archives be expandable in a later tree?
- **Q7, the command line:** is changing Ctrl+Enter to insert a root-relative path acceptable?
  It differs from the classic panel, but it is the only way that is correct with a root cwd.
- **Q8, Compare directories:** may it simply be disabled in tree mode for v1?
