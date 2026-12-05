# 454 panel tree view - research A: core panel architecture

Analyst A of four. Angle: how a "Tree" display mode (Alt+1, VS Code-like explorer, per-panel root,
indentation of 4 characters by default) could be built into the existing panel. Read-only study of
the tree at branch `454-panel-tree-view` (HEAD `151a37c5`). Every claim cites `file:line` (paths
relative to `src/` unless they start with `specs/`).

---

## 1. The reserved tree slot today

### 1.1 Every reference to `VIEW_MODE_TREE`

| Site | What it does |
|------|--------------|
| `plugins/shared/spl_com.h:428` | `#define VIEW_MODE_TREE 1` - plug-in-visible constant (next to BRIEF 2 ... TILES 6). |
| `salamdr4.cpp:800` | `CViewTemplates::CViewTemplates()` creates template 0 as `Set(0, VIEW_MODE_TREE, LoadStrU8(IDS_TREE_VIEW), 0, TRUE, TRUE)` - flags 0 = only the Name column. |
| `salamdr4.cpp:1720` | `CSalamanderView::SetViewMode` (the plug-in's `CSalamanderViewAbstract`) maps `VIEW_MODE_TREE` to template index 0 and calls `SelectViewTemplate(0, ...)`, which refuses (below) - a plug-in asking for the tree gets nothing. |
| `dialogs4.cpp:1111` | Configuration > Views list: the mode column shows `IDS_TREE_VIEW_NAME`. |

Related: `CViewTemplate::Mode` (`salamand.h:381-393`) is fixed per slot ("the Mode variable is fixed
for all ten views", `salamand.h:397-399`). The only readers of `Mode` are the configuration dialog
(`dialogs4.cpp:1109`), `BuildColumnsTemplate` (`fileswn9.cpp:2244`, Brief only) and the plug-in
view object (`salamdr4.cpp:1710`, `1715`).

The strings exist and say "Reserved": `lang/texts.rc2:970` (`IDS_TREE_VIEW_NAME`) and
`lang/texts.rc2:973` (`IDS_TREE_VIEW`), ids in `texts.rh2:2302` and `texts.rh2:2311`. Renaming them
is an English-text change -> the two-stage `.slt` refresh is owed by the feature (CLAUDE.md,
translations rule, 084).

### 1.2 How slot 0 is skipped or hidden

| Place | Guard | Effect |
|-------|-------|--------|
| `CFilesWindow::IsViewTemplateValid` | `fileswn2.cpp:1113` `if (templateIndex < 1) // tree is not supported yet return FALSE` | every Alt+digit / menu route asks this first |
| `CFilesWindow::SelectViewTemplate` | `fileswn2.cpp:1128` `if (templateIndex == 0) return FALSE;` | second guard (plug-in `SetViewMode`, panel-config load, tabs) |
| same, mode mapping | `fileswn2.cpp:1141-1158`: the list-box mode is chosen **by template index**, `// case 0: newViewMode = vmTree;` is commented out (`fileswn2.cpp:1144`); index 0 would fall to `default: vmDetailed` | there is no `vmTree` in `CViewModeEnum` (`filesbox.h:15-22`) |
| `CFilesWindow::GetNextTemplateIndex` (Alt+mouse wheel) | `fileswn2.cpp:1071-1107` wraps between 1 and 9, never 0 | |
| `CMainWindow::FillViewModeMenu` (View menu of Left/Right, the toolbar *Views* drop-down) | `mainwnd3.cpp:1343` `if (i == 0) // tree view is not shown yet continue;` | |
| Configuration > Views page | row 0 is listed ("Reserved", `Alt+1`, `dialogs4.cpp:1100-1132`), but its columns/smart-mode controls are disabled: `dialogs4.cpp:1171` (`// tree a brief ma disabled checkboxy`), `StoreControls` writes flags only for `index >= 2` (`dialogs4.cpp:1222`), `EnableControls` `index < 2` (`dialogs4.cpp:1252`), rename/move/delete only for `index > 6` (`dialogs4.cpp:1291-1312`) | |
| Toolbar checker | `mainwnd1.cpp:3133-3145` checks only `CM_ACTIVEMODE_2/3` (Brief/Detailed buttons) from `GetViewTemplateIndex()` (`mainwnd1.cpp:2931`) | no tree button |

### 1.3 What Alt+1 does today

Alt+1 is handled in three places, all of which compute index 0 and stop at
`IsViewTemplateValid(0) == FALSE`:

- the panel's key handler `fileswn0.cpp:1928-1942` - sets `SkipSysCharacter = TRUE`
  (`fileswn0.cpp:1940`) so there is **no beep**: Alt+1 is a silent no-op;
- the command line `editwnd.cpp:827-840` - same, silent;
- `WM_COMMAND CM_ACTIVEMODE_1` / `CM_LEFTMODE_1` / `CM_RIGHTMODE_1` (`mainwnd3.cpp:3352-3374`;
  ids `resource.rh2:532-543`) - unreachable from the UI because the menu never inserts slot 0.

Alt+1 is reserved for the core: `IsSalHotKey` lists ALT+'1' as "panel mode" (`keyboard.cpp:246-256`),
so no plug-in can have taken it. **The binding needs no new key plumbing** - lifting the two guards
plus the menu/wheel/dialog skips makes Alt+1 select template 0.

### 1.4 Persistence of the slot

- `CViewTemplates::Save/Load` (`salamdr4.cpp:940-1022`): template i is stored under
  `View Templates\<i+1>` (key name from `itoa(i < 9 ? i + 1 : 0)`, `salamdr4.cpp:945`, `966`) - slot 0
  is key `1`. On load the seven built-in names are re-seeded from resources (`salamdr4.cpp:990-1018`),
  so a new `IDS_TREE_VIEW` text reaches existing configurations automatically; template 0's flags
  are loaded as saved (0 today).
- The settings import (245) treats slot 0 the same way (`cfgimport.cpp:3757-3790`).
- Each panel saves its template index as `View Type` (`mainwnd2.cpp:1695-1696`, per tab
  `mainwnd2.cpp:1728`) and restores it via `SelectViewTemplate(value, ..., salamanderIsStarting=TRUE)`
  (`mainwnd2.cpp:2805-2810`). **Downgrade check**: an older build that reads `View Type = 0`
  calls `SelectViewTemplate(0)` -> `FALSE` (`fileswn2.cpp:1128`), and the panel keeps its default
  Detailed template (`fileswn1.cpp:1538`). Safe, no crash, no lost setting (Constitution II).
- Panel tabs (078) store `ViewTemplateIndex` per tab (`paneltabs.cpp:244`) and restore it only if
  `IsViewTemplateValid` (`paneltabs.cpp:346-348`) - once slot 0 is valid, tabs carry the tree mode,
  but **not** the tree's expanded state (new per-tab state would be needed, see 4.4).

---

## 2. The panel's data model and drawing

### 2.1 Objects

- `CFilesWindow` (`fileswnd.h:820`) derives from `CFilesWindowAncestor` (`fileswnd.h:528`), which owns
  the location: `Path` (UTF-8, `fileswnd.h:531`), `PanelType` (disk / archive / plug-in FS),
  `ArchiveDir`, `ZIPArchive`, `ZIPPath` (`fileswnd.h:545-563`), `PluginFS` + `PluginFSDir`
  (`fileswnd.h:566-568`).
- The listing shown: `CFilesArray* Files; CFilesArray* Dirs;` (`fileswnd.h:576-577`).
  `CFilesArray` is `TDirectArray<CFileData>` with an owning / non-owning switch (`salamand.h:31-74`).
- `CFileData` (`plugins/shared/spl_com.h:203-239`) is **plug-in ABI**: Name (UTF-8 since 104), Ext,
  Size, Attr, LastWrite, DosName, `PluginData`, NameLen and bit flags (Selected, Dirty, Hidden, ...).
  There is no free field for depth or parent; `PluginData` is used by archives/FS and set to `-1`
  ("ignored") on disk (`fileswn3.cpp:285`). Any per-row tree data must live in a side array.
- `CFilesBox` (`filesbox.h:100-237`) is the list window: `TopIndex`, `XOffset`, `ItemsCount`,
  `ViewMode`, `ItemHeight/Width`, header line (`CHeaderLine`, `filesbox.h:54`), bottom scroll bar.
- `FocusedIndex` (`fileswnd.h:986`), `SelectedCount` (`fileswnd.h:588`), the quick-search state
  (`fileswnd.h:960-984`, 244), `IconCache` + icon reader thread (`fileswnd.h:844-861`),
  `VisibleItemsArray` (icon priority, `fileswnd.h:749-790`), `TopIndexMem` (`fileswnd.h:894`).

### 2.2 How a listing is filled and sorted

`ReadDirectory` (`fileswn3.cpp:62`, ~1,700 lines) - for a disk path:

1. ends a running quick-search view if one is (`fileswn3.cpp:75-80`), destroys `Files`/`Dirs`,
   sleeps and releases the icon cache (`fileswn3.cpp:83-95`);
2. rebuilds the column template (`fileswn3.cpp:99-103`), sets icon size from the view mode
   (`fileswn3.cpp:113-114`), `SetCurrentDirectory(GetPath())` (`fileswn3.cpp:139`);
3. enumerates **one folder** with `SalFindFirstFile(GetPath()+"\*")` (`fileswn3.cpp:329`) ...
   `SalFindNextFile` (`fileswn3.cpp:883`), applying hidden/system rules and the panel filter
   (`fileswn3.cpp:474-516`), adding `".."` as the first directory when not at a root
   (decision `fileswn3.cpp:245-275`, handling `523`, `616`, second pass `902-907`),
   `Dirs->Add(file)` (`fileswn3.cpp:630`),
   `Files->Add(file)` (`fileswn3.cpp:720`), and an icon-cache entry per item that needs its own icon
   (`fileswn3.cpp:800-870`) - the entry's key `NameAndData` is the **bare name** (`fileswn3.cpp:808-815`, `854-860`);
4. `SortDirectory()` (`fileswn3.cpp:1001` -> `fileswn3.cpp:1770-1785` ->
   `SortFilesAndDirectories(files, dirs, SortType, ReverseSort, SortDirsByName)`), sorts the icon
   cache by name (`fileswn3.cpp:1041-1042`).

Archives come from `ArchiveDir` (the whole archive tree is in memory: `CSalamanderDirectory::GetDirs(path)`
/ `GetFiles(path)`, `zip.h:198-203`); plug-in file systems list only their **current** path
(`ListCurrentPath`, `plugins/shared/spl_fs.h:346`, after `ChangePath`, `spl_fs.h:324`).

`CommonRefresh` (`fileswn1.cpp:2612-2690`) = directory line + command-line prompt, `ReadDirectory`,
find the suggested focus **by name** in `Dirs` then `Files` (`fileswn1.cpp:2640-2680`),
`RefreshListBox`.

### 2.3 The index model - the central fact

A row index `i` means: `i < Dirs->Count` -> `Dirs->At(i)` (a directory), otherwise
`Files->At(i - Dirs->Count)` (a file). **Directories first, then files, all from one folder.**
`".."` can only be `Dirs[0]` (`fileswn4.cpp:513-519`). The list box draws row `r` as item `r`
(`filesbx1.cpp:237-243`: `DrawBriefDetailedItem(HPrivateDC, index, ...); index++`), hit-tests
row -> item as `itemY + TopIndex` (`filesbx1.cpp:1902-1906`), and the keyboard moves the focus by
`+-1` / `+-page` in that same space (`fileswn0.cpp:2580-2700`).

Size of this assumption (counted in `src/*.cpp`):

- `< Dirs->Count` / `- Dirs->Count` style index arithmetic: **248 sites in 16 files** (fileswn0 50,
  fileswn5 30, fileswn1 26, fileswn2 25, fileswn9 25, fileswn7 19, shellsup 17, fileswn8 16, ...);
- `Dirs->At(` 233 sites / 25 files, `Files->At(` 175 / 23, `Dirs->Count + Files->Count` 88 / 12;
- `GetPath()` **308 sites in 28 files**; `GetZIPPath()` 61 / 15.

The plug-in API exposes the same model: `GetPanelItem` enumerates `Dirs` then `Files` and returns
`isDir = i < Dirs->Count` (`zip.cpp:1190-1215`); `GetPanelFocusedItem` (`zip.cpp:1167`),
`GetPanelSelectedItem`, `SelectPanelItem`, `SetPanelFocusedItem` (`plugins/shared/spl_gen.h:1326-1394`)
hand out `CFileData` whose `Name` the plug-in joins to `GetPanelPath` (`zip.cpp:1011`).

### 2.4 What assumes "all items are in one directory"

- **Operations**: `BuildScriptMain` takes `sourcePath = GetPath()` (`fileswn6.cpp:1577-1578`) and
  appends each selected item's `Name` (`fileswn6.cpp:1672-1686`); the target name is the item's
  `Name` too.
- **Shell context menu**: `CreateIContextMenu2(hOwner, rootDir, files, ...)` (`shellib.cpp:2112`,
  `2168`) binds one parent folder and calls `IShellFolder::GetUIObjectOf` with child PIDLs
  (`shellib.cpp:2068`, `2136`) - Windows' own rule: one parent per call.
- **Execute** (Enter/double-click) builds `GetPath() + Name` with `SalPathAppend`
  (`fileswn2.cpp:143-150`); an archive is entered with `ChangePathToArchive` (`fileswn2.cpp:316`), a
  directory (branch `fileswn2.cpp:352`) with `ChangePathToDisk` (`fileswn2.cpp:398` for `..`,
  `fileswn2.cpp:450` for a subfolder).
- **Icon reader**: full path = `window->GetPath()` + `NameAndData` (`fileswn1.cpp:592-603`, `876-878`),
  and refuses anything at or over `MAX_PATH` (`fileswn1.cpp:876`, falls back to a simple icon).
  `CIconCache::GetIndex(name, ...)` is a binary search by name (`icncache.cpp:211`); the draw code
  looks icons up by the bare name (`fileswn4.cpp:248`, `279`).
- **Refresh merge**: `RefreshDirectory` re-sorts old and new listings by name and merges them to keep
  selection and focus (`fileswn0.cpp:3227-3253`) - names are unique only inside one folder.
- **Focus by name** after a path change (`fileswn1.cpp:2640-2680`), quick-search keys (244),
  highlight masks (`fileswn4.cpp:611`), info line (`ItemFocused`, `fileswn2.cpp:1239-1300`).

### 2.5 How Brief/Detailed draw, and where indent + expander go

- Mode switch: `CFilesBox::SetMode` (`filesbox.h:158`); paint loop per mode in
  `CFilesBox::PaintAllItems` (`filesbx1.cpp:178`, Detailed at `filesbx1.cpp:212-260`) and
  `PaintItem` (`filesbx1.cpp:453`).
- Item painter for both: `CFilesWindow::DrawBriefDetailedItem` (`fileswn4.cpp:493`). Name cell layout:
  - icon rectangle `iconRect.left = rect.left` (scrolled by `XOffset`), width `1 + 16 + 1`
    (`fileswn4.cpp:577-578`), icon at `iconRect.left + 1` (`fileswn4.cpp:583`), drawn by
    `DrawIcon` (`fileswn4.cpp:129`, call at `fileswn4.cpp:601`);
  - name text from `r.left = x + 1 + IconSizes[ICONSIZE_16] + 1` to `x + Columns[0].Width`
    (`fileswn4.cpp:648-651`);
  - the other Detailed columns follow at `Columns[i]` offsets.
  - **The indent and the expander belong between `rect.left` and the icon**: shift `iconRect.left`
    and `r.left` by `depth * indentPx + expanderPx`. The same constant offset appears in the hit
    test `labelR.left = IconSizes[ICONSIZE_16] + 2 - XOffset` (`filesbx1.cpp:1911`) and in the label
    width measurement (`filesbx1.cpp:1938-1995`), in quick rename's rectangle
    (`fileswn5.cpp:2791-2880`) and in the drag image.
- Name column width: Brief measures every name with GDI each `RefreshListBox`
  (`fileswn2.cpp:3940-3976`); Detailed computes column widths in `fileswn2.cpp:4017+` (smart mode
  narrows the Name column). A tree adds `maxDepth * indentPx + expanderPx` to the widest name.
- "4 characters" of indent needs the panel font's average character width; only
  `FontCharHeight` is kept today (`mainwnd1.cpp:1440`, declared `salamdr1.cpp:277`) - a
  `FontCharAvgWidth` (from the same `TEXTMETRIC`) must be added.
- Template 0 with flags 0 already yields a Name-only column set (`BuildColumnsTemplate`,
  `fileswn9.cpp:2236-2290`); the Detailed header line, the dark header painter
  (`ThemePaintDarkHeaderItem`, 407) and horizontal scrolling all come for free if the tree uses the
  `vmDetailed` layout.
- Number of view-mode branches if a new enum value were added: `vmDetailed` appears 83 times
  (filesbx1 38, filesmap 14, fileswn0 17, fileswn2 10, ...), `vmBrief` 64 times.

---

## 3. Integration options

### (A) Tree = Detailed layout + a "tree projection" of the panel's arrays (recommended family)

`SelectViewTemplate(0)` already falls to `vmDetailed` (`fileswn2.cpp:1157-1159`). Keep the list box
in `vmDetailed` and key all tree behaviour on `ViewTemplate->Mode == VIEW_MODE_TREE` (one helper
`IsTreeView()`), not on a new `CViewModeEnum` value - that avoids visiting 147 `vmBrief/vmDetailed`
branches. A tree model (nodes: listing of each loaded folder, expanded flag, depth) is projected
into the panel's arrays. The hard question is the **dirs-first index model** (2.3): a tree in VS
Code order (`A`, `A\A1`, `A\x.txt`, `B`, ...) interleaves folders and files, so it can not be
represented as "row i < Dirs->Count is a directory". Two sub-variants:

- **(A1) Item space stays dirs-first; display order is a permutation.** `Dirs` = every visible folder
  node, `Files` = every visible file node (non-owning copies, as 244's visible arrays), plus
  `RowToItem[]` / `ItemToRow[]`. Every command, selection bit, plug-in call and the 248 arithmetic
  sites keep working in item space. Only *spatial* code translates: the paint loop
  (`filesbx1.cpp:237-243`), hit test (`filesbx1.cpp:1902-1912`, label rect `1938-1995`),
  `GetItemRect` / `EnsureItemVisible` / `EnsureItemVisible2` / `IsItemVisible` / `PredictTopIndex` /
  `GetVisibleItems` (`filesbox.h:174-210`), `SetCaretIndex`'s scroll optimisation
  (`fileswn0.cpp:1006-1018`), arrow/page/Home/End navigation (`fileswn0.cpp:2580-2700`), Shift-range
  and drag-box selection (`CFilesMap`, `filesmap.cpp:45-290`), and the icon-priority range
  (`fileswna.cpp:998-1014` treats visible items as a contiguous index range). Estimated
  **~60-100 touched sites, mostly in filesbx1.cpp / fileswn0.cpp / filesmap.cpp / fileswna.cpp**.
- **(A2) Row = item, drop dirs-first in tree mode** - replace every `index < Dirs->Count` test by an
  accessor. 248 + 408 sites across 25 files; the plug-in `GetPanelItem` contract would change.
  Too wide; rejected.

Naming inside A: an item's `Name` can be either

- **(N1) the root-relative path** (`src\app\main.cpp`): every `GetPath() + Name` site - Execute, the
  icon reader (`fileswn1.cpp:876`), `BuildScriptMain`'s source, drop targets, plug-ins'
  `GetPanelPath + Name` - yields the right full path *without change*; names stay unique across the
  tree, so the icon cache (sorted by name) and the refresh merge by name still work. Cost: every
  site that uses `Name` as a **single component** must take the last component: drawing (strip
  prefix), `Ext` (must point into the last component only - `spl_com.h:211`), quick rename / rename
  (`fileswn5.cpp:2192-2880`), the copy/move **target** name (`BuildScriptMain`, else copying
  `src\a.cpp` to `D:\out` makes `D:\out\src\a.cpp` or fails), highlight masks, quick-search keys,
  Name sort keys, the info line. Plug-ins that treat `Name` as a component (Renamer-like) would see
  a path.
- **(N2) the bare name + a side array of parent paths**: drawing and component users are unchanged,
  but every path builder (308 `GetPath()` sites and every plug-in) silently builds
  `root\main.cpp` instead of `root\src\app\main.cpp` - **a wrong file, possibly an existing one of the
  same name at the root**. That violates "Never lose the user's data". Rejected.

So the recommended form is **A1 + N1**: wrong component use shows up as a visible oddity (a path in
a name, a refused rename), never as an operation on another file.

Pros of A1+N1: one panel, one painter (Dark theme, quick-search tint, highlight masks, selection
colours, icon overlays), the existing header, sort UI, horizontal scroll, drag and drop, context
menus (per folder, see risks), command line, info line, plug-in API all keep working on the same
arrays; Alt+1 plumbing already there.

Cons: a permutation layer the CFilesBox has never had; every `Name`-as-component site needs an
audit; selection across several folders reaches code that assumes one parent (shell context menu,
`CreateIContextMenu2`; copy target naming).

### (B) A separate child control in place of `CFilesBox`

Own window (owner-drawn, or `SysTreeView32` - already themed for dialogs in `themes.cpp:1342-1346`),
own model, own focus/selection. The panel's `Dirs`/`Files` would then not be what the user sees, so
every command, F-key, plug-in call and 244's quick search would act on something else - exactly the
divergence 244 removed ("commands, selection commands and plug-ins act only on what is shown",
`specs/FEATURE-HISTORY.md:2885-2890`). To fix that, the control would have to feed the panel
arrays anyway (= A), plus duplicate the painter, keyboard, drag-drop, quick rename and Dark
painting. A common control also can not draw the Detailed columns, the 244 tint or the highlight
masks. **Rejected** unless the tree is only a navigation pane (C).

### (C) Folder-only navigation pane (Explorer's left pane) inside the panel

A narrow folder tree beside the normal listing; the listing shows the focused folder. Cheap and
safe (the listing keeps the one-folder model), but it is not the VS Code explorer the maintainer
asked for (files inside the tree). Worth offering as a fallback scope if A proves too costly.

### (D) Tree as a plug-in file system (`project:` FS)

Isolation is good, but a plug-in FS loses the core's disk operations, shell context menus,
the icon reader's disk path and change notifications; plug-ins can not list other folders without
`ChangePath`. **Rejected.**

### Judgement of A1+N1 against the listed concerns

| Concern | Effect |
|---------|--------|
| Quick search (244) | While `QFActive`, `Dirs`/`Files` are non-owning views of the full listing and every code that replaces, sorts or releases them calls `QFSuspend`/`EndQuickSearch` first (CLAUDE.md rule 244; `fileswn0.cpp:434-441`). Expand/collapse **replaces** the arrays, so it must suspend or end the search. Stacking 244's view on top of the tree projection doubles the maps (visible->full, row->item). Better: make the search a parameter of the projection (matches + their ancestor folders, VS Code's filter), and keep 244's prefix-only path for v1 if needed. Trap from 244: "sorting the visible arrays would break the maps". |
| Selection | `CFileData::Selected` lives in the copies; 244 writes per-copy state back whole - the projection must do the same (selection of collapsed descendants is kept in the model). Selecting a folder + its own child is legal for display but a Copy/Delete would act twice. |
| Focus | `FocusedIndex` stays in item space; the box maps to rows. Focus by name after refresh (`fileswn1.cpp:2640-2680`) works with N1 names. |
| Sorting | `SortFilesAndDirectories` sorts one folder (`fileswn3.cpp:1778`): sort each node's children with it, then re-project. `RefreshDirectory` temporarily forces `stName` for its merge (`fileswn0.cpp:3227-3253`). |
| Icon thread | One `IconCache` per listing; expanding adds entries -> `SleepIconCacheThread`, add, sort, wake (244 trap: wake only if it ran). Keys are N1 relative names. Paths >= `MAX_PATH` get simple icons (`fileswn1.cpp:876`). |
| Refresh on change | See 5. Today a notification re-reads the one folder and merges; the tree needs per-folder refresh. |
| Columns / header | Free (Detailed). The Configuration > Views page must enable columns and smart mode for slot 0 (`dialogs4.cpp:1171`, `1222`, `1252`). |
| Horizontal scroll | Free; widest-name computation must add the indent (`fileswn2.cpp:4017+`). |
| Dark theme | Rows, header and tint free; the expander glyph must be painted by the program in the label colour (like `ThemePaintDarkHeaderItem`'s chevron, 407) and checked by pixels, not bits (CLAUDE.md, 407). If the glyph comes from the icon set it needs a Fluent 2 file + dark variant (416, `check_iconset.py`). |
| Archives | Feasible later: `ArchiveDir` holds the whole tree (`zip.h:198-203`), no I/O on expand. |
| Plug-in FS | Not feasible generically: an FS lists only its current path (`spl_fs.h:324`, `346`). Plug-ins also compare `view->GetViewMode() == VIEW_MODE_DETAILED` to add their columns (zip `main.cpp:838`, 7zip `7zip.cpp:1671`, ftp `fs4.cpp:97`, unrar `unrar.cpp:1884`, nethood, undelete, regedt, folders, demoplug) and FTP/Folders/RegEdit call `SetViewMode(VIEW_MODE_DETAILED, ...)` (ftp `fs3.cpp:1235`, `fs4.cpp:103`, folders `fs1.cpp:546`, regedt `fs4.cpp:261`), which would throw the panel out of template 0. `CSalamanderView::GetViewMode` returns `ViewTemplate->Mode` (`salamdr4.cpp:1708-1711`), i.e. `VIEW_MODE_TREE` = 1 in tree mode: no plug-in expects it. |

---

## 4. Current path versus the tree's root

### 4.1 What depends on the panel path (facts)

| Consumer | Site |
|----------|------|
| Directory line + history entry | `DirectoryLineSetText` (`fileswn1.cpp:1895-1940`, `PathHistory->AddPath` at `1912`, `1917`) |
| Back/forward history | `RefreshPathHistoryData` (`fileswn2.cpp:1734`), must run after the search ends (244) |
| Command-line prompt | `CommonRefresh` -> `EditWindowSetDirectory` (`fileswn1.cpp:2620-2625`; `mainwnd1.cpp:1238`) |
| Process current directories | `UpdateDefaultDir` (`mainwnd1.cpp:524`; calls in `fileswn2.cpp:1865`, `fileswn3.cpp:2032`, ...), `SetCurrentDirectory(GetPath())` in `ReadDirectory` (`fileswn3.cpp:139`) and operations (`fileswn6.cpp:1502`) |
| Window title | `SetWindowTitle` (`mainwnd1.cpp:1962-2000`, `TitleBarShowPath`) |
| Change notification | `ChangeDirectory(this, GetPath(), ...)` (`fileswnb.cpp:187`, `517`) |
| Operations source | `BuildScriptMain` (`fileswn6.cpp:1577-1578`) |
| Shell context menu | `CreateIContextMenu2(rootDir, ...)` (`shellib.cpp:2168`) |
| Saved panel location, tabs | `PANEL_PATH_REG` (`mainwnd2.cpp:1694`), `CaptureActiveTab` (`paneltabs.cpp:244`) |
| Hot paths / define hot path | Ctrl+digit / Ctrl+Shift+digit (`keyboard.cpp:246-256`), `GotoHotPath` (`mainwnd3.cpp:3324`, `3330`) |
| Top-index memory on Back | `TopIndexMem` (`fileswnd.h:403-420`), cleared when the view mode changes (`fileswn2.cpp:1219-1220`) |

### 4.2 Two candidate mappings

- **(R1) panel path = tree root.** The tree is a way of showing `Path`. Every consumer above keeps
  its meaning (title, directory line, history, command line, notifications, saved location, tabs).
  "Set the root" = navigate the panel there (drive menu, hot path, history, `..`); `..` / Backspace
  re-roots one level up (`Execute` / `CtrlPageUpOrBackspace`, `fileswn0.cpp:2499`). Enter on a
  folder toggles it instead of `ChangePathToDisk` (`fileswn2.cpp:450`); Ctrl+PgDn or a command could
  still "enter" (re-root).
- **(R2) panel path follows the focused node's folder.** Every arrow key across a folder boundary
  would be a path change: `ChangeDir` machinery, history spam, snooper re-registration, re-reads,
  quick search ended at each path change (244). Rejected.
- **(R3) a pinned root separate from the path** (maintainer's "set a root folder per panel"): a
  stored per-panel root; Alt+1 on a panel with a pinned root navigates there and shows the tree;
  leaving the root (drive change, hot path) either unpins or switches the template back. It is R1
  plus remembered state.

**Recommendation: R1 as the model, with an optional pinned root (R3) as a thin layer on top** - the
root is persisted per panel (and per tab) and Alt+1 goes to it; inside the tree the panel path
always equals the root. Commands that create something ("where?") must choose between root and
"folder of the focused node" individually (F7, new file Shift+F4, paste, drop on empty space,
target of F5/F6 from the other panel) - see open questions.

### 4.3 Expanded state

Lives in the tree model, not in `CFileData`. Persisting it (per root, per tab) needs storage: per
CLAUDE.md rule 428 a file the program keeps goes into `GetUserDataFolderW`'s folder, registry
values under `SalCfgBaseKey()` / `SALAMANDER_ROOT_REG`, never a literal key (343).

---

## 5. Change notifications

### Today

- One background thread `ThreadSnooperBody` (`snooper.cpp:47`). Base objects first: `WantDataEvent`,
  `TerminateEvent`, `BeginSuspendEvent`, `SharesEvent` (`snooper.cpp:76-83`); then **one handle per
  panel window** (`WindowArray` / `ObjectArray`, `snooper.cpp:12-13`).
- `AddDirectory` / `ChangeDirectory` (`snooper.cpp:567`, `695`) open
  `FindFirstChangeNotificationW(path, bWatchSubtree = FALSE, FILE_NAME | DIR_NAME | ATTRIBUTES |
  SIZE | LAST_WRITE)` (`snooper.cpp:587-592`, `736`, `773`).
- `WaitForMultipleObjects` over all handles (`snooper.cpp:98-100`) - Windows limit 64 handles, 4
  already used.
- A signal carries **no path**: the thread posts `WM_USER_REFRESH_DIR` to the panel
  (`snooper.cpp:319-321`) and the panel re-reads its whole folder and merges (`RefreshDirectory`,
  `fileswn0.cpp:3143`); a 200 ms pause between refreshes (`REFRESH_PAUSE`, `consts.h:1510`); suspend
  mode during operations (`snooper.cpp:107-270`).
- Known trap (372): folders without notifications (WSL 9P, some network) were re-listed with a
  `Sleep(400)` on every activation; now a background check decides
  (`specs/FEATURE-HISTORY.md:5761-5775`).

### What a tree needs

| Option | Pros | Cons |
|--------|------|------|
| `bWatchSubtree = TRUE` on the root, same snooper | one handle, minimal change | no path: any change anywhere below the root (an unexpanded `node_modules`, `.git`, a build's `obj\`) re-reads every expanded folder - continuous churn during builds |
| one `FindFirstChangeNotification` per expanded folder | precise per folder | the single `WaitForMultipleObjects` caps at 60 handles for both panels; the arrays are keyed by window, not folder |
| **`ReadDirectoryChangesW(root, subtree, overlapped)` in a tree watcher**, map each changed relative path to its parent node, refresh only expanded folders, debounce; buffer overflow -> refresh all expanded | precise, one handle per tree, paths known | new code; precedents in the tree: Git Client `gcwatch.h` (recursive watch with a relevance filter, 449) and Markdown Viewer's watcher (430); no notifications on 9P / some shares - keep 372's fallback |

Recommendation: the third, as a tree-only watcher that posts "refresh node X" to the panel, while
the snooper keeps watching the root folder (so the non-tree code path is unchanged). Each node
refresh = list one folder, merge by name into the node (the same merge idea as
`RefreshDirectory`), re-project, keep focus/selection.

---

## 6. Performance

- **Listing**: one `FindFirstFile` loop per folder (`fileswn3.cpp:329-883`); expand is lazy, so the
  cost is per opened folder. The loop body must be factored out of `ReadDirectory` into "list one
  folder into a `CFilesArray`" (filters, hidden rules, link/offline flags, icon-cache entries) -
  otherwise the tree diverges from what Detailed shows.
- **Layout**: `RefreshListBox` measures every item's name with GDI (`fileswn2.cpp:3940-3976` Brief,
  Detailed similar). 244 measured **335 ms for the first keystroke over 100k non-ASCII names - the
  list layout** (`specs/FEATURE-HISTORY.md:2913-2914`). Expanding a 100k-entry folder therefore
  costs roughly that again on every expand/collapse unless widths are cached per node and the
  projection is updated incrementally (insert/remove a row range, not rebuild).
- **Projection**: rebuilding `Dirs`/`Files` copies + `RowToItem` is O(visible rows) memory moves -
  cheap compared with layout, but it must not run per keystroke of a search over 100k rows.
- **Icons**: per-file icon reads only for items with own icons (exe, ico, lnk ...); others use the
  association icon. The reader prioritises visible rows (`VisibleItemsArray`) - needs the row
  mapping (A1). Deep paths (`node_modules` > 260 characters) get simple icons
  (`fileswn1.cpp:876`), not errors.
- **Deep trees / cycles**: never auto-expand; an "expand all" must stop at reparse points
  (junctions, symlinks - `node_modules` from pnpm is junction-based; the repository's own trap 437/438
  is git following such junctions) and have a node/row budget.
- **Cancellation**: `ReadDirectory` on a slow network path shows the "reading" wait window and can
  be cancelled (`SuppressAutoRefresh`, `fileswnd.h:533`); expanding a node must be cancellable the
  same way and must not block the UI thread for a hung share (372's lesson).

---

## 7. Relevant FEATURE-HISTORY entries and their traps

- **244** quick-search filter (`specs/FEATURE-HISTORY.md:2885-2915`): visible arrays are non-owning
  whole-struct copies, per-copy state written back whole; suspend before replace/sort/release;
  sorting visible arrays breaks maps; waking an icon reader the caller had put to sleep crashed the
  close path; per-position `SalNameEqualCI` cost seconds per keystroke on non-ASCII names; a drop
  from an archive/FS ending the source search would extract hidden selected items; 100k layout
  335 ms. -> The tree projection is the same pattern and inherits every one of these traps.
- **376** (`specs/FEATURE-HISTORY.md:5846-5866`): `EndQuickSearch(TRUE)` lays out without drawing
  before a path change; `QFFinishDeferredPaint` guard in `Execute`. -> Enter on a folder in the
  tree (toggle, not path change) must not leave a deferred paint pending.
- **078** panel tabs (`specs/FEATURE-HISTORY.md:361-380`): a tab is a remembered view state;
  switching = capture -> pre-set view -> unchanged `ChangeDir` -> restore. -> Tree expanded state and
  root are new per-tab state.
- **372** (`specs/FEATURE-HISTORY.md:5761-5775`): folders without change notifications.
- **407** (`specs/FEATURE-HISTORY.md:6564-6590`): Dark header items are program-painted
  (`CDRF_SKIPDEFAULT`), a format flag must be drawn there too and verified by pixels -> the expander
  glyph.
- **416/417** icon set (`specs/FEATURE-HISTORY.md:6803-6870`): a new toolbar button (e.g. "Tree")
  needs a Fluent 2 icon + dark variant; Classic is never restyled.
- **418** rebar: same chrome in both themes (CLAUDE.md).
- **069** (`salamdr4.cpp:820-825`): template names are UTF-8 with a byte limit `VIEW_NAME_MAX` 30.
- **092** name identity (`SalNameEqualOrdinalCI`) for any "same name" decision - node lookups by
  name included; **097/098** a path is never cut - relative names can exceed `SAL_FIND_NAME_U8`
  buffers used for single components (e.g. `fileswn4.cpp:228`, `filesbx1.cpp:1944`); with N1 every
  such buffer must take only the last component or move to heap.
- **084**: new/renamed strings ("Tree", indent option) need the `.slt` refresh in the same feature.

---

## Recommended architecture

1. **Mode**: enable template 0 (lift `fileswn2.cpp:1113`, `1128`; include 0 in
   `GetNextTemplateIndex`, `FillViewModeMenu`, the Views page); the list box stays `vmDetailed`;
   tree behaviour keyed on `ViewTemplate->Mode == VIEW_MODE_TREE`. Rename `IDS_TREE_VIEW(_NAME)`.
   Switching Detailed <-> Tree must force a re-read (the `needRefresh` test at `fileswn2.cpp:1186-1188`
   sees no mode change).
2. **Scope v1: disk panels only.** In an archive or plug-in FS the tree template shows the flat
   Detailed listing (and reports `VIEW_MODE_DETAILED` to plug-ins' `SetupView`, so their columns
   appear). Archives (whole tree in `ArchiveDir`) as a follow-up.
3. **Model**: a `CPanelTree` (pure parts in a header under `src/common/` with saltests: projection,
   row<->item maps, expand/collapse splice, relative-name building, last-component helpers) holding
   per-folder listings produced by a "list one folder" function factored out of `ReadDirectory`.
4. **Projection (A1 + N1)**: `Dirs` = visible folder nodes, `Files` = visible file nodes, as
   non-owning copies whose `Name` is the root-relative path; `RowToItem`/`ItemToRow` used only by
   the list box, navigation, range/drag selection and icon priority. The root's `..` stays row 0.
5. **Drawing**: indent `depth * indentChars * avgCharWidth` + expander before the icon in
   `DrawBriefDetailedItem` and the matching hit-test/label/quick-rename rectangles; program-painted
   expander in both themes; last component only as the label.
6. **Root**: panel path = root (R1), optional pinned root per panel/tab (R3).
7. **Keys**: Right/Left = expand/collapse or go to child/parent row (plain Left/Right only scroll
   horizontally in Detailed today, `fileswn0.cpp:2719-2762`; Ctrl+Left/Right scroll five steps,
   `fileswn0.cpp:2530-2556`, and can keep the horizontal scroll in Tree);
   Enter on a folder = toggle; numeric `+`/`-`/`*` are taken by select/unselect/invert today - leave them.
8. **Watcher**: a tree watcher (`ReadDirectoryChangesW`, subtree, debounced) refreshing only
   expanded nodes; snooper unchanged for the root.
9. **Commands across folders**: v1 allows operations whose code is path-safe with N1 (view, edit,
   delete, copy/move with **last-component target names**), and for the shell context menu with a
   multi-folder selection either refuses or groups per parent (open question).

## Main risks, ranked

1. **Name-as-component sites with N1 names** (target names in copy/move/pack, rename, `Ext`,
   fixed `SAL_FIND_NAME_U8` buffers, plug-ins that treat `Name` as a component). A missed site
   produces wrong target paths - needs a full audit + probe rows per operation (data-loss class).
2. **Row/item permutation in `CFilesBox` and navigation**: every spatial assumption missed = focus
   jumping, wrong range selection, wrong drag-box selection. Contained but subtle.
3. **Interplay with quick search (244)**: two view layers over the same arrays; replace/sort without
   suspend corrupts the maps. Needs a single projection that includes the search.
4. **Multi-folder selection** reaching one-parent code (shell context menu, `CreateIContextMenu2`;
   operations that compute one source drive/type from `GetPath()`, `fileswn6.cpp:1495-1530`; a
   folder and its own descendant selected together).
5. **Refresh/notification**: churn under build trees, overflow, network shares without
   notifications; refresh must keep expansion, focus and selection.
6. **Performance** of layout for huge expanded folders (335 ms per 100k measured), deep trees,
   junction cycles.
7. **Plug-in contract**: `GetPanelItem`-family returns relative names in tree mode;
   `GetViewMode` value; plug-ins forcing `SetViewMode(VIEW_MODE_DETAILED)`. Probably a contract in
   `specs/454-*/contracts/` and an interface note (ABI unchanged, semantics new).

## Open questions for the maintainer

1. **Root**: is the tree root simply the panel's current folder (navigate = re-root), or a separate
   pinned root per panel that Alt+1 returns to? If pinned: per tab too? What happens when the user
   navigates elsewhere while in Tree mode - leave Tree, or re-root?
2. **Enter on a folder**: toggle (VS Code) or enter = re-root (Commander habit)? Which key re-roots?
3. **Where do F7 (new folder), new file, paste and a drop on empty space create things** - in the
   root or in the folder of the focused node (VS Code does the latter)? And F5/F6 *into* a tree
   panel from the other panel: target = root or focused folder?
4. **Copying a nested file to the other panel**: target `other\main.cpp` (VS Code-like, file only)
   or `other\src\app\main.cpp` (keep the relative structure)?
5. **Multi-select across folders**: allowed (VS Code allows it) or limited to one folder? If
   allowed, the Windows context menu can only be built per parent folder.
6. **Columns in Tree**: Name only (VS Code) by default, but configurable like Detailed (size,
   date...)? Should Tree have its own column widths (it has its own template slot, so yes by default)?
7. **Archives and plug-in file systems**: flat Detailed fallback in v1, or should archives get the
   tree in v1?
8. **Quick search in Tree**: filter to matches + their ancestor folders (VS Code), search only the
   visible rows, or also unexpanded folders (that means listing them)?
9. **Persisted expansion**: remember expanded folders per root across restarts (and per tab)?
10. **Indent unit**: "4 characters" of the panel font's average width, or pixels at 96 DPI scaled?
    Range of the option (e.g. 1-12)? Indent guides (VS Code's vertical lines) wanted?
11. **Hidden/filtered items and `.gitignore`**: should the tree honour the panel filter and the
    hidden-files setting only (as Detailed does), or also offer VS Code-like excludes (`node_modules`,
    `.git`)?
12. **Toolbar**: a "Tree" toolbar button (needs a Fluent 2 icon + dark variant, 416) or Alt+1 and the
    Views menu only?
