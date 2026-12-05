# 454 panel tree view - research, agent D: configuration, compatibility, cross-cutting concerns

Scope of this note: where the Tree mode touches configuration storage, the Configuration dialog,
translations, the icon set / Dark theme / DPI, the plug-in ABI, robustness rules, testability and
public surfaces. Everything below was read at `151a37c5` (branch `454-panel-tree-view`); line
numbers are of that tree. No source file was changed.

---

## 1. Configuration storage

### 1.1 What exists today for template 0

- **The ten view templates** are `CViewTemplates::Items[VIEW_TEMPLATES_COUNT]` (10, `src/salamand.h:337`),
  each `CViewTemplate { Mode, Name[VIEW_NAME_MAX=30], Flags, Columns[9], LeftSmartMode, RightSmartMode }`
  (`src/salamand.h:381-393`). The header says "the first views cannot be moved or deleted; they can,
  however, be renamed; the Mode variable is fixed for all ten views" (`src/salamand.h:397-399`).
- **Defaults**: the constructor sets `Set(0, VIEW_MODE_TREE, LoadStrU8(IDS_TREE_VIEW), 0, TRUE, TRUE)`
  (`src/salamdr4.cpp:800`), 1-6 the built-ins, 7-9 empty Detailed (`:801-811`).
- **Save** (`src/salamdr4.cpp:938-958`): one subkey per template under `Settings\View Templates`
  (`SALAMANDER_VIEWTEMPLATES_REG`, `src/mainwnd2.cpp:481`, written at `:1903-1905`). Key name =
  Alt digit: template *i* goes to key `i+1`, template 9 to `0` - so **template 0 (Tree) is stored in
  subkey `1`**. Values: `Name` (REG_SZ), `Flags`, `Columns` (hex string, 512 bytes buffer),
  `Left/Right Smart Mode`. **`Mode` is never stored** - it always comes from the constructor.
- **Load** (`src/salamdr4.cpp:960-1029`): a template is taken only when `Name`, `Flags` and `Columns`
  are all present; then for indexes 0-6 the name is **overwritten by the program's own string**
  (`case 0: resID = IDS_TREE_VIEW`, `:994`, applied at `:1022`, feature 069 comment). So a stored
  name of template 0 is irrelevant: renamed, emptied or "Reserved" in any language - after load it
  is the current `IDS_TREE_VIEW` text. The Views page also refuses rename/delete for 0-6
  (`GetEnabledFunctions` `index > 6`, `src/dialogs4.cpp:1297`). There is no path by which a user's
  configuration can make template 0 "hidden" (empty name) - unless a hand-edited registry gives a
  valid name **and** the load somehow skips the re-seed, which it does not.
- **Per-panel state** (`CMainWindow::SavePanelConfig`, `src/mainwnd2.cpp:1684-1745`): under
  `Settings\Left Panel` / `Right Panel`: `Path` (REG_SZ), `View Type` (DWORD = template index),
  `Sort Type`, `Reverse Sort`, `Header Line`, `Directory Line`, `Status Line`, `Enable Filter`,
  `Filter`; plus feature 078's `Tabs\<n>` subkeys (each `Path`, `View Type`, `Sort Type`, `Reverse
  Sort`, `Enable Filter`, `Filter`) and `Active Tab`. The `Tabs` key is **`ClearKey`'d and rewritten
  whole** on every save (`:1709-1711`).
- **Load** (`LoadPanelConfig`, `src/mainwnd2.cpp:2796-2900`): `View Type` goes straight to
  `SelectViewTemplate(value, ...)` (`:2810`); tab records go through `SalTabRecordClamp`
  (`src/common/saltabs.cpp:26-39`), which maps `ViewTemplateIndex < 1` to **2** (Detailed) - the
  struct comment says "0 = tree, unsupported" (`src/common/saltabs.h:32`); a saltests check pins it
  (`src/saltests/saltests.cpp:2164-2167`).

### 1.2 The guards that keep template 0 dead today (all must change, consistently)

| Site | What it does now |
|---|---|
| `CFilesWindow::SelectViewTemplate` `src/fileswn2.cpp:1128` | `if (templateIndex == 0) return FALSE;` |
| `CFilesWindow::SelectViewTemplate` `src/fileswn2.cpp:1141-1158` | `//case 0: newViewMode = vmTree;` commented out; `CViewModeEnum` (`src/filesbox.h:15-22`) has no `vmTree` |
| `CFilesWindow::IsViewTemplateValid` `src/fileswn2.cpp:1113` | `if (templateIndex < 1) // tree is not supported yet` |
| `CFilesWindow::GetNextTemplateIndex` `src/fileswn2.cpp:1085-1103` | wraps at 1..9 (Alt + mouse wheel, `src/filesbx1.cpp:1792`) |
| `CMainWindow::FillViewModeMenu` `src/mainwnd3.cpp:1343` | `if (i == 0) // tree view is not shown yet` - Left / Right menus and the Views toolbar drop-down |
| `SalTabRecordClamp` `src/common/saltabs.cpp:32` | tab view index 0 -> 2 (+ saltests) |
| Views page `src/dialogs4.cpp:1171`, `:1252` | columns list disabled for index < 2 ("tree a brief ma disabled checkboxy") |
| `CSalamanderView::SetViewMode` `src/salamdr4.cpp:1718-1743` | a plug-in's `VIEW_MODE_TREE` -> template 0 -> `SelectViewTemplate` returns FALSE = no-op today |
| `CFilesWindow` constructor `src/fileswn1.cpp:1538` | initial template 2 |
| `mainwnd1.cpp:2935-2936` | `customizeLeftView = leftViewMode > 1` (column-customisation enablers; Tree stays excluded automatically) |

Key handlers already route Alt+1 to index 0 and ask `IsViewTemplateValid` first: panel
`src/fileswn0.cpp:1928-1941`, command line `src/editwnd.cpp:827-840`, menu commands
`CM_ACTIVEMODE_1`/`CM_LEFTMODE_1`/`CM_RIGHTMODE_1` `src/mainwnd3.cpp:3352-3374`. Alt+1 is already
reserved for "panel mode" in `IsSalHotKey` (`src/keyboard.cpp:246-256`), so no plug-in hot key can
own it - no conflict to resolve.

### 1.3 Upgrades, imports, downgrades

- **From 0.1.0 .. 0.4.0**: subkey `View Templates\1` exists with name "Reserved" (or its
  translation), `Flags` 0 and some `Columns`. Load replaces the name; `Mode` comes from the
  constructor. **No migration is needed and no `THIS_CONFIG_VERSION` bump** (now 106,
  `src/mainwnd2.cpp:153`) - unless the spec decides template 0 should get non-zero default `Flags`
  (e.g. Size/Date columns in the tree): stored `Flags` 0 from every old configuration would then
  override the new default. If Tree is meant to show columns, either keep them outside the
  template's `Flags` or gate a one-time default with a config-version check (as
  `ConfigVersion < 23` does for template 6, `src/salamdr4.cpp:968`).
- **No stored configuration has `View Type` = 0** today (SelectViewTemplate refused it, so it was
  never the current template). There is therefore no "a user suddenly starts in Tree" risk.
- **Settings import from Altap / Open Salamander** (245, `src/cfgimport.cpp:3733-3800`): template 0
  of the old program is also "Tree" (never implemented there), imported names of 0-6 are replaced by
  the program's (`:3757`, `:3783`). Imported `Flags`/`Columns` of template 0 land as they are - same
  caveat as above. Panel `View Type` is not imported by 245 (templates only) - no change needed.
- **Downgrade** (0.5 configuration opened by 0.4.0): `View Type` = 0 -> old `SelectViewTemplate`
  returns FALSE -> panel keeps Detailed (constructor). Tab record 0 -> clamped to 2. Unknown new
  values are ignored. But an old build **clears the `Tabs` subkey on save** - any per-tab tree
  values written there are lost on a round-trip through an old version (acceptable; state it).
  New values must use **new names** - an old build reading a value whose size outgrows its buffer
  shows "Error Loading Configuration" (`GetValueAux` is not quiet for `ERROR_MORE_DATA`,
  `src/regwork.cpp:115-158`).

### 1.4 Where tree state should live

Rules: `SALAMANDER_ROOT_REG` / `SalamanderConfigurationRoots[0]` only, opened under
`SalCfgBaseKey()` (CLAUDE.md; 343; 428; enforced by `tools/check_portable_regsites.py`). The existing
`SaveConfig`/`LoadConfig` path already opens the root correctly (`src/mainwnd2.cpp:1781`), so new
values written inside `SavePanelConfig`/`LoadPanelConfig` and the `Configuration` key inherit it.

Proposed placement (to be confirmed by the spec):

| Data | Where | Type |
|---|---|---|
| Tree options (indent in characters, guides on/off, ...) | `Settings\Configuration`, new names (e.g. `Tree Indent`, `Tree Guides`) as recent options do (`CONFIG_QUICKSEARCHFILTER_REG` 244 `:308`, `CONFIG_TOOLBARICONSET_REG` 416 `:331`) | REG_DWORD, read quietly, clamped (absent / out of range = default) |
| Tree root of a panel | `Settings\Left Panel` / `Right Panel`, new value (e.g. `Tree Root`) | REG_SZ, UTF-8 via the facade, read with a size probe into a heap / `SAL_MAX_PATH_UTF8` buffer (`PANEL_PATH_REG` precedent `:2802`) |
| Tree root of a tab | the tab's `Tabs\<n>` subkey | REG_SZ; `CSalTabRecord` is a pure struct in `saltabs.h` - adding a field of `SAL_MAX_PATH_UTF8` (~98 KB) per tab on top of the existing `Location` of 2 x that; consider a heap string instead of another fixed array |
| Expanded folders | a subkey (e.g. `Tree Expanded`) with numbered REG_SZ values, **relative to the root**, or one REG_MULTI_SZ | **string types only**: the portable store rewrites the program folder into `$(PortableDir)` only in REG_SZ / REG_EXPAND_SZ / REG_MULTI_SZ (`src/portstore.cpp:244-249`); a REG_BINARY list would pin a USB stick's drive letter |

Size limits: the registry has no hard small limit, but values above ~2 KB are discouraged and each
path can be ~98 KB in UTF-8. The expanded set needs an explicit cap (count and total bytes) and a
rule for what is dropped - **an entry is dropped whole, never truncated** ("a path is never cut").
Entries outside the root, duplicates (by exact bytes) and entries that no longer exist are dropped
at save or at restore. Relative storage also makes a moved project folder keep its expansion when
only the root is re-pointed.

Portable edition (428): nothing special beyond "string types" and "through `SalCfgBaseKey()`". A
root inside the portable folder is rewritten to `$(PortableDir)\...` automatically and expanded
back on the next start, even on another drive letter. `Default Directories` is the only key kept
absolute (`KeyKeepsAbsolutePaths`, `src/portstore.cpp:236-239`) - not relevant here.

Settings import 245: none of the new values come from Altap/Open Salamander; nothing to add to the
allow-list. **Export / Import Configuration** carry them automatically (whole-key `.reg`).

---

## 2. Configuration UI

- **Views page** `CCfgPageView` (`src/cfgdlg.h:559`, `src/dialogs4.cpp:1070-1560`, template
  `IDD_CFGPAGE_VIEWS` `src/lang/lang.rc:181-207`). It lists all ten templates, including row 0: name
  column = `IDS_TREE_VIEW` (today the text **"Reserved"**), mode column = `IDS_TREE_VIEW_NAME`
  ("Reserved"), key column "Alt+1" (`src/dialogs4.cpp:1096-1134`). Row 0 cannot be renamed,
  deleted or moved (`GetEnabledFunctions` `index > 6`; `SwapItems` refuses index < 2,
  `src/salamdr4.cpp:837-842`); its columns list and width/smart-mode controls are disabled
  (`:1171`, `:1252`). So **the user already sees a "Reserved / Alt+1" row** - the feature turns it
  into "Tree", which is the natural place to point at tree options.
- **The page is full**: the last control ends at y = 229 of 231 DLU. The **Panels page** is full as
  well (last control y = 218 + 12 = 230, `src/lang/lang.rc:2054-2096`). Tree options therefore do
  not fit on either without a redesign.
- **A new page** is the precedent (feature 312 added *Tabs*). Cost: the page list in
  `CConfigurationDlg` is positional (`src/dialogs4.cpp:717-745`); a page inserted in the middle
  shifts `Configuration.LastFocusedPage` and the hard-coded `mode` -> page numbers (`:695-701`:
  15 Hot Paths, 14 User Menu, 23 Viewers, 13 Views, 1 Panels, 12 Drives). 312 needed
  `SalCfgPageIndexFrom311` (`src/common/saltabs.cpp:420`, saltests `:2346-2350`) and a detection of
  "written before" (`src/mainwnd2.cpp:4224-4227`). Options:
  - (a) a child page under *Views* (`Add(&PageTree, &PageView)` - the tree dialog supports children,
    see `PageViewEdit`/`PagePP`), inserted at 14: every index >= 14 shifts by one -> a second
    remap function (`...From453`) + saltests + the three `mode` constants;
  - (b) a top-level page appended after index 28: no index moves, but it sits at the bottom of the
    list, far from Views/Panels;
  - (c) a *Tree options...* button on the Views page enabled when row 0 is selected, opening a small
    dialog: no index moves, discoverable from the row the user already associates with Alt+1; but the
    Views page has no free room for a button either without moving controls.
  Recommendation: (a) with the remap, following 312 exactly (it is tested and documented).
- **New strings** (CLAUDE.md: free slots in an existing string bundle; two-stage `.slt` refresh by
  the run itself, stop-rules §2.13; 8 enabled languages: en + cs, de, fr, nl, hu, ro, sk, es;
  `translations/languages.cfg`):
  - `IDS_TREE_VIEW` (13686) and `IDS_TREE_VIEW_NAME` (13675, `src/texts.rh2:2302,2311`,
    `src/lang/texts.rc2:970,973`) already exist with English "Reserved" and **human-provenance**
    translations in every language ("Vyhrazený", "Reserviert", ... - `translations/*/salamand.slt`
    rows 3367/3377; `.origin` `STRINGTABLE:131:13675` / `STRINGTABLE:132:13686` = `human`).
    Changing the English to "&Tree"/"Tree" is a **changed entry**: `match.py` keeps the old
    translation by id (245 trap) - step 2 of §2.13 must set both keys to `english_fallback` in each
    language's `salamand.origin`, or the menus would say "Tree" in English and "Vyhrazený" in Czech.
  - Accelerator: "&Tree" is free in English among &Brief, &Detailed, &Icons, T&humbnails, T&ypes,
    Ti&les; other languages are deduplicated by the pipeline - read back the whole menu (416 trap: a
    merge can move an existing accelerator).
  - `VIEW_NAME_MAX` is 30 **bytes** of UTF-8 (`src/salamand.h:338`; 069: the longest shipped name is
    16 bytes); "Tree" translations are short - safe.
  - New option/command strings: DeepL drifts to the informal register for de/fr/nl/es - translate
    with `--formality prefer_more` and pin in `translations/ui-overrides.json` under `_feature_454`
    (precedents `_feature_312`, `_feature_404`).
  - A new dialog/page must be laid out for the longest language: probe it in all 8 languages
    (244 did "Configuration page in 9 languages"; 409: clipped labels).

---

## 3. Visual: icons, Dark theme, DPI, accessibility

- **Icon set rule (416/417)**: "a new button needs a Fluent 2 file and its dark variant"
  (`tools/brand/fluent-icons/check_iconset.py` checks every name `ToolBarButtons[]` in
  `src/toolbar4.cpp` asks for, light and dark, palette contrast >= 3:1, nanosvg-parsable paths).
  - Tree mode itself needs **no new toolbar button**: it is reached through the existing *Views*
    drop-down (`Views.svg`, filled by `FillViewModeMenu`) and Alt+1.
  - A new command that gets a toolbar button (e.g. *Set as tree root*) needs `<Name>.svg` +
    `dark\<Name>.svg` in `src/res/iconsets/fluent/`, a Classic file in `toolbars\` (+ dark), and the
    generator pin; Classic is never restyled - it gets its own glyph, not a Fluent one.
  - **Expander chevrons and indent guides are row content, not toolbar icons.** Two choices:
    (1) draw them with GDI (a 1-px polyline chevron, a dotted/solid vertical line) in the panel's
    current colours - no icon-set files, scales with the font, identical in both sets; (2) SVG
    chevrons from the set (Fluent `ChevronRight`/`ChevronDown` + dark, Classic `+`/`-` boxes) - then
    `check_iconset.py` must learn the new names and both sets need them. Option 1 avoids the 416
    machinery and the nanosvg arc trap; a spec decision (open question Q6).
- **Dark theme**: the panel has five colour schemes + Dark (`src/cfgimport.cpp:3714`
  `SalamanderColors, ExplorerColors, NortonColors, NavigatorColors, UserColors`;
  `UpdateCurrentColorsForTheme`, 028). Guides/chevrons must take their colour from the current
  scheme (text / grey text / a blend with the background), with a probe of the painted pixels in
  both themes, never only the flags (CLAUDE.md, 407). Adding a **new colour entry** to the Colors
  page would mean a new stored colour in every scheme and the Dark palette - avoid unless the
  maintainer wants it configurable. If Tree shows a header line (columns), it is painted by
  `ThemePaintDarkHeaderItem` like Detailed (044/049/407). The quick-search tint (`SalQFTint`, 244)
  and selection/cursor full-row backgrounds must also cover the indent area consistently.
- **DPI**: the core is **system DPI aware** (424: "the core stays system aware"; only WebView2 hosts
  are per-monitor v2, `src/common/webhost/webhost.cpp:43-70`). "4 characters" should be defined as
  N x a width measured from the **panel font** (`UseCustomPanelFont` / `LogFont`,
  `src/mainwnd2.cpp:4239`) - e.g. `tmAveCharWidth` or the width of "0" - so it scales with the font
  and with system DPI automatically; never a pixel constant. The definition must be pure and
  tested (font width, N, depth -> x offset, clamped so a deep tree cannot overflow `int`). Note
  VS Code's default `workbench.tree.indent` is 8 **px** (max 40), so 4 average characters (about
  28 px at 96 DPI in Segoe UI 9 pt) is indeed ~3.5x wider. 125-200 % is not drivable on the hidden
  desktop (416/417/418 limits) -> a release-checklist line.
- **Accessibility**: the core panel exposes **nothing** to screen readers - no `WM_GETOBJECT`,
  `IAccessible`, UIA provider or `NotifyWinEvent` anywhere in the core (only the Git Client plug-in,
  `src/plugins/gitclient/gcchrome.cpp`, `gcprogress.cpp`). Tree mode is no worse than other views;
  the spec should say so explicitly and not promise Narrator support. **Keyboard-only use** must be
  complete: expand/collapse, go to parent node, expand all/collapse all below, set/clear root - all
  without a mouse. Left/Right already have meanings in Detailed (horizontal scroll) and Brief
  (column move); the spec must state what they do in Tree (VS Code: Right = expand / first child,
  Left = collapse / parent). Any new shortcut must go into `IsSalHotKey` (`src/keyboard.cpp`) and
  `help/.../shortcuts_keyboard.htm`.

---

## 4. Plug-in API

- `VIEW_MODE_TREE` = 1 has always been in the public header (`src/plugins/shared/spl_com.h:428`),
  documented as a possible return of `CSalamanderViewAbstract::GetViewMode` ("tree/brief/detailed/
  icons/thumbnails/tiles", `:550`). `CSalamanderView::GetViewMode` returns `Panel->ViewTemplate->Mode`
  (`src/salamdr4.cpp:1708-1711`), so in Tree mode plug-ins will receive 1 for the first time.
- **All in-tree consumers are safe**: every `GetViewMode()` caller tests `== VIEW_MODE_DETAILED` or
  `!= VIEW_MODE_DETAILED` and otherwise returns (7zip `7zip.cpp:1671`, demoplug, folders
  `fs1.cpp:542`, ftp `fs4.cpp:97`, nethood, regedt `fs4.cpp:259`, sftp `listing.cpp:197-199`,
  undelete, unrar, zip `main.cpp:838`). None `switch`es over the value. Folders/FTP/RegEdt call
  `SetViewMode(VIEW_MODE_DETAILED, ...)` only when already Detailed. Third-party plug-ins could have
  handled `VIEW_MODE_TREE` from the header; no evidence any does.
- `SetViewMode(VIEW_MODE_TREE)` from a plug-in becomes **effective** after the change (template 0 is
  valid). The header says a mode change by a plug-in is permanent. Decide whether a plug-in may
  switch a panel into Tree (probably: yes only where Tree is supported, otherwise keep the no-op).
- **The real ABI risk is not the mode number but the panel-item contract.** `CFileData::Name` is
  "allocated name (without a path)" (`spl_com.h:205`), and `GetPanelItem` / `GetPanelSelectedItem` /
  `GetPanelFocusedItem` (`spl_gen.h:1326-1344`) hand out items that plug-ins combine with
  `GetPanelPath` (`:1292`). In the core alone there are **308 `GetPath()` call sites** in `src/*.cpp`
  (counted), most of them `GetPath() + "\\" + name`: delete, copy, move, rename, F3/F4, icon reader,
  overlays (058), thumbnails, drag and drop, the user menu's `$(FullName)`, plug-in commands. If Tree
  rows of nested folders sit in `Dirs`/`Files` and keep a path-less `Name`, **every such site acts
  on `<panel path>\<name>` - another file, or nothing**: F8 on `src\util\a.txt` in a tree rooted at
  `C:\proj` would delete `C:\proj\a.txt` if it exists. This is the data-loss class CLAUDE.md
  guards against. The spec must pick one model and make it a stated constraint:
  - **M1 - "the panel path follows the focus"**: `GetPath()` is always the parent folder of the
    focused row, and multi-selection is confined to one folder (or commands refuse a cross-folder
    selection). Plug-ins see an ordinary one-folder panel. Every focus move across folders is a
    path change for the core (snooper, history, `QFActive` rule 244, `TopIndexMem`) - heavy.
  - **M2 - "the panel path is the root; rows carry their relative path"**: a parallel core-only
    array per row (depth, parent, relative path) and every command routed through a single
    "full path of row i" accessor; plug-in enumeration either receives only root-level rows or a new
    appended API. Requires auditing all 308 sites (or blocking non-root rows from every command).
  - **M3 - "Tree is a navigation view only"**: commands act only on the root-level folder's items /
    on the focused row through an explicit full path; a selection across folders is refused with a
    message. Smallest blast radius.
  Whatever the model, **`CFileData` must not grow** (it is embedded by value in plug-in-visible
  arrays; ABI append-only rule) - per-row tree data lives in a core-side array.
- **Contract needed?** If plug-ins only ever see the mode number 1 and one-folder semantics: no new
  interface, no `LAST_VERSION_OF_SALAMANDER` bump - but write a short contract
  (`specs/454-*/contracts/`) stating what `GetViewMode`, `SetViewMode(VIEW_MODE_TREE)` and the
  panel-item functions mean in Tree mode. If any new method is added (e.g. "full path of a panel
  item", "tree root of panel"), it is an append to an abstract class -> interface 112, `spl_vers.h`
  history, contract (449's 111 is the current tree value).
- Archives and plug-in file systems: listing nested levels needs the plug-in (`ListCurrentPath` per
  folder) or the archive directory tree. Open question Q3 - recommended v1 scope is disk paths only
  (`ptDisk`), with a defined behaviour when the panel enters an archive/FS while in Tree mode.

---

## 5. Robustness

- **Long paths / encoding**: every path is UTF-8 / WTF-8 (066), buffers `SAL_MAX_PATH_UTF8`
  (`src/common/salpath.h:23` = 3 x 32767 + 1) or heap; a row whose full path does not fit is
  **refused** (shown, but commands refuse with `IDS_TOOLONGPATH`), never truncated (097/098/101).
  The indent prefix must not be built into the name string (no padding text in `Name`); drawing
  offsets only. Lone-surrogate names must expand and collapse (066 probe fixtures). Comparisons:
  `SalPathEqualOrdinalCI` / `SalPathHasPrefixOrdinalCI` for "is under the root" (092, never a byte
  length guard).
- **Junction / symlink cycles**: expanding follows directory reparse points just like Enter does
  today; a junction to an ancestor makes an infinite tree. Rules to state: (a) never expand
  automatically (restore, "expand all") into a reparse directory - only an explicit user expand;
  (b) refuse an expand whose target identity (volume serial + file id, `CSalFileIdentity`,
  `src/common/salsamefile.h`) is already on the ancestor chain, or whose depth exceeds a cap; (c)
  "expand all" has a node cap and is cancellable. 197's principle applies to any **recursive**
  action started from the tree: never descend into a reparse directory not proven plain
  (`SalDeleteAsDirLinkDecision`, `src/common/salreparse.h`).
- **Unreadable folders** (access denied, offline cloud placeholder, a vanished network share): the
  expand shows an inline error row or a status message and leaves the node collapsed - never a
  modal per node during a restore of many expanded folders; never blocks the UI thread on a dead
  UNC path (the panel's listing is synchronous today - a restore of 200 expanded network folders
  must not hang the start).
- **Removable / network drive disappearing**: the snooper watches only **non-recursive**
  `FindFirstChangeNotificationW(..., FALSE, ...)` handles (`src/snooper.cpp:587,736,773`) in one
  `WaitForMultipleObjects` array (`:98`) - at most 64 handles in total with its own control events.
  One watch per expanded folder does not scale; either one recursive watch on the root
  (`bWatchSubtree = TRUE` / `ReadDirectoryChangesW`) or refresh-on-activation for nested levels.
  A root that no longer exists at start: fall back like `Path` does (the panel's existing
  "path not found" route), keep the stored root for when the drive comes back (spec decision).
- **Huge folders**: 100k items in one expanded node - 244 measured 335 ms first keystroke over 100k
  names as the list layout; flattening must be incremental (expand inserts a block, does not rebuild
  the whole visible list) and the icon reader must be bounded to visible rows.
- **Case twins** (`src/common/salcasetwins.h`, 252/261): a case-sensitive folder can hold `D` and
  `d`. The expanded set must key nodes by exact bytes; a restore matches exact first and falls back
  to case-insensitive only when unique (`SalNamePickIndex` precedent, 261). Otherwise expanding `d`
  re-expands `D` too.
- **Hidden/system display and filters**: the tree must apply the same visibility rules on every
  level as the flat panel: *Hide files and directories with hidden or system attribute* (Ctrl+H,
  `Configuration.NotHiddenSystemFiles`, `src/cfgdlg.h:191`), the panel filter (files only, as
  today), and *Hide Selected Names* (`CFilesWindow::HiddenNames`, `src/fileswnd.h:1029` - per panel,
  names without a folder; decide whether it applies to nested levels).
- **Quick Search (244, standing rule)**: while `QFActive` (`src/fileswnd.h:972`), `Dirs`/`Files` are
  non-owning views; **expand/collapse replaces the arrays**, so it must call `QFSuspend` /
  `EndQuickSearch` (`src/fileswnd.h:1637,1658`) first, and a root change ends the search before
  `RefreshPathHistoryData`. Spec decision: does quick search filter only visible (expanded) rows
  (recommended) or the whole subtree (= Find)?
- **TopIndexMem / history**: `SelectViewTemplate` clears `TopIndexMem` on a mode change
  (`src/fileswn2.cpp:1218-1220`); expanding is not a path change and must not add to the Back
  history or `Default Directories`.
- **Tabs (078/312)**: switching tabs is capture -> preset -> `ChangeDir` -> restore. A tab in Tree
  mode must capture/restore its root and expansion, and *Reopen Closed Tab* (312) likewise.

---

## 6. Testability

### 6.1 Pure decisions for a header under `src/common/` (e.g. `saltreeview.h`) with saltests

1. **Indent math**: `(depth, indentChars, charWidthPx, glyphPx) -> x offset`, clamps of
   `indentChars` (stored value -> [min, max], absent/garbage -> 4), overflow-safe for depth 1000.
2. **Option decode**: `SalTreeIndentFromStored(read, value)` in the style of
   `SalIconSetFromStored` (`src/common/saliconset.h:34-37`).
3. **Flattening**: a node list with expanded flags -> visible row order (dirs then files per level,
   sort applied per level, `..` handling at the root), and the row range a collapse removes /
   an expand inserts.
4. **Focus after collapse/expand/refresh**: focused row inside a collapsed subtree -> the collapsed
   node; a deleted focused row -> neighbour (the 078 `SalTabsIndexAfterClose` style).
5. **Path-under-root**: `SalPathHasPrefixOrdinalCI` at a component boundary (`C:\proj` vs
   `C:\proj2`), drive roots, UNC roots, trailing separators, WTF-8 names.
6. **Expanded-set persistence**: relative-path encode/decode, drop-not-truncate, dedupe, cap by
   count and bytes, entries outside the root dropped, exact-then-unique-CI matching on restore
   (case twins).
7. **Cycle/depth guard**: identity on ancestor chain -> refuse; depth cap.
8. **View index rules**: `IsViewTemplateValid(0)`, `GetNextTemplateIndex` wrap including/excluding
   0 (per decision), `SalTabRecordClamp` no longer mapping 0 -> 2 (update the existing check at
   `src/saltests/saltests.cpp:2164-2167`), config-page index remap if a page is inserted.

### 6.2 GUI probe rows (hidden desktop, `tools/run_on_hidden_desktop.ps1`, style of
`specs/453-modern-folder-picker/probe/mfp453_probe.ps1` with 098's `fix_probe_lib.ps1`, registry
backed up / restored / SHA-compared)

| Row | PASS condition |
|---|---|
| alt1-enter | Alt+1 in a panel at the fixture: mode = Tree (template index 0 read back), rows = root's children |
| menu-views | Left/Right menu and Views drop-down list "Tree\tAlt+1", checked when active |
| expand-collapse | expand node -> children rows at depth 1 with measured x offset = 4 x char width; collapse removes them |
| indent-option | indent 1 and 8 set via the page -> painted offsets scale; restart keeps the value |
| root-set | set root on a sub-folder; restart; panel shows the same root and expansion |
| persist-values | registry shows the new values with exact bytes; portable build: `$(PortableDir)` in the `.reg` |
| downgrade | configuration saved by the new build opened by the build of `main`: starts in Detailed, no error box |
| upgrade | 0.4.0-shaped registry (template subkey `1` = "Reserved"): Views page row 0 shows "Tree", menus localised in 8 languages |
| long-path | a 300-character nested folder expands; a command on a too-long row is refused, nothing cut |
| wtf8 / cjk | lone-surrogate and CJK names expand, display, round-trip in the expanded set |
| junction-cycle | a junction to an ancestor: restore does not follow it; explicit expand stops at the guard |
| unreadable | access-denied sub-folder: node stays collapsed, one message or inline row, no modal storm |
| case-twins | case-sensitive folder `D` + `d`: expand only `d`, restart, only `d` expanded |
| delete-safety | F8 / F6 / F5 on a nested row act on that row's full path (negative control: a same-name file at the root survives) - **the key data-loss row** |
| quick-search | type in Tree with QS filter on; expand during search; no crash, rule 244 respected |
| hidden-files | Ctrl+H toggles hidden nested items |
| plug-in path | enter a ZIP / FTP from Tree: behaviour as decided; plug-ins' column code unaffected |
| dark-pixels | guides/chevrons painted pixels in Default and Dark (captures), header line if shown (407) |
| cfg-page-8-langs | the tree options page laid out without clipping in all 8 languages (409) |
| snooper | a file created in an expanded nested folder appears (or the documented refresh rule holds) |

### 6.3 Owed to a person (release checklist lines)

Real mouse (clicking the chevron, drag and drop out of nested rows), real keyboard feel of
Left/Right, 125-200 % DPI, High Contrast, Narrator (expected: no tree semantics, as today), a real
USB stick removed while expanded, a slow network share.

---

## 7. Documentation and public surfaces

- **help/** (English only for every language: `helpdir = ENGLISH` in `translations/languages.cfg`):
  - `help/src/hh/salamand/environment_selview.htm` - "Currently we offer six types of views" and the
    Alt+2..Alt+0 list (`:37-40`) - add Tree and Alt+1;
  - `help/src/hh/salamand/configuration_views.htm` - row 0, and where tree options are;
  - `help/src/hh/salamand/shortcuts_keyboard.htm:258` ("Alt+0..9") plus new tree keys;
  - a new `configuration_tree.htm` if a page is added (+ `salamand.hhc` / `.hhk` entries, the page's
    `PSH_HASHELP` topic id).
- **CHANGELOG.md**: an entry under `## [Unreleased]` (`CHANGELOG.md:13`) in the house form
  (*Before / Now / Limitation / For maintainers*); version/date only by `/tandem-release`.
- **PRIVACY.md** - decision: **yes, update in the same change.** The statement enumerates what the
  settings contain: "the folders open in the panels and in their tabs" (`PRIVACY.md:36-38`). A tree
  root is close to that, but a **list of expanded folders** is a new kind of stored path list (it
  can reveal project/folder names well beyond the open folder), i.e. "a change to what is stored"
  (CLAUDE.md trigger). One sentence in *Settings and history*: the tree root of each panel and tab
  and the folders expanded under it are kept with the settings; plus whether they follow *Save
  history* / *Clear History* (precedent: the Git Client's recent list "follows *Save history* and
  is removed by *Clear History*", `PRIVACY.md:149-153`). The validity paragraph at the end
  (`PRIVACY.md:614-636`) gains "In 0.4.0: no tree root or expanded folders are stored" - written at
  release time by `/tandem-release`, but the claim sentence itself goes in with the feature.
- `specs/FEATURE-HISTORY.md`: entry at the end + the index row "User-facing features".

---

## 8. Relevant traps from FEATURE-HISTORY

- **069**: view names are UTF-8; built-in names re-seeded on load; `VIEW_NAME_MAX` is a byte limit.
- **078 panel tabs**: tab persistence rewrites the whole `Tabs` key; legacy panel values keep
  describing the active tab "for older builds"; `SalTabRecordClamp` maps view 0 -> 2; tab switch is
  capture -> preset -> unchanged `ChangeDir` -> restore; a USB drive arriving during a switch once
  landed wrongly (`BeginStopRefresh`/`EndStopRefresh`).
- **244 quick search**: `Dirs`/`Files` non-owning while `QFActive`; sorting the visible arrays breaks
  the maps; a per-position `SalNameEqualCI` cost seconds on non-ASCII names; 100k-name layout 335 ms.
- **245 import**: `merge.py` keeps an id's machine (and human) text when its English changes - the
  "Reserved" -> "Tree" change needs `english_fallback`; DeepL formality `prefer_more`; Bash
  here-documents collapse backslashes (write scripts with the editor, CLAUDE.md 123).
- **312 tabs keys**: inserting a Configuration page shifts `LastFocusedPage` and the `mode`
  constants - needed `SalCfgPageIndexFrom311` and a "written before" marker.
- **343 settings root**: never a literal key; probes copy `0.1` to `Settings` after their own backup;
  a probe on an empty registry meets the 245 import offer.
- **407 / 044 / 049**: dark header painted by the program - a flag (sort arrow) must be drawn there
  too, and probes check pixels.
- **416 / 417**: new button -> Fluent + dark + Classic; `check_iconset.py`; nanosvg arc sweep trap;
  incremental `build.cmd` does not copy runtime data (`full` does) - a missing set folder silently
  falls back; 125-200 % not drivable.
- **418**: never hide chrome in Dark to avoid light pixels; probe starts from one exported
  configuration (the program saves bars on exit).
- **428 portable**: string values only are relativised; configuration code through `SalCfgBaseKey()`
  (`check_portable_regsites.py`).
- **197 / 388**: never descend into a reparse directory not proven plain; walks decide from the
  listing's tag.
- **252 / 261**: case twins - pick the byte-identical name, else the only CI match.
- **058**: path sinks that still treat names as ANSI break non-ASCII folders silently (icons,
  overlays, change notifications) - every new per-row path must go through `SalU8ToW`.

---

## Constraints the spec must state

1. Template 0 keeps its index, its Alt+1 key and its registry subkey `View Templates\1`; `Mode` stays
   code-defined; no configuration migration and no `THIS_CONFIG_VERSION` bump (unless Tree gets
   default columns - then gated).
2. All guards in the table of 1.2 change together; `SalTabRecordClamp` and its saltests updated.
3. A configuration written by the new build opens in an older build without an error box and falls
   back to Detailed; new data uses new value names only.
4. Tree options in `Settings\Configuration` (DWORD, quiet read, clamped, absent = default 4 / ...);
   roots and expanded folders as **string** values under the panel / tab keys, through
   `SalCfgBaseKey()`; expanded set relative to the root, capped, entries dropped whole, never cut.
5. Commands never act on `<panel path>\<name>` for a row of another folder - the chosen model
   (M1/M2/M3) is stated, with a probe row proving a same-name file at the root survives.
6. `CFileData` and every exported struct keep their layout; per-row tree data is core-side.
7. Plug-ins: `GetViewMode` may return `VIEW_MODE_TREE`; meaning of panel-item functions in Tree is
   written down in a contract; any new method is append-only with an interface bump.
8. Indent defined in panel-font character widths, default 4, configurable within a stated range;
   no pixel constants; DPI follows the font.
9. Chevrons and guides drawn in the current scheme's colours in both themes, pixel-checked; Classic
   icon set not restyled.
10. Reparse directories are never followed automatically; an ancestor-identity / depth guard
    prevents cycles; unreadable folders do not raise a modal per node.
11. Quick-search rule 244 holds for every array replacement (expand, collapse, refresh, root change).
12. Hidden/system and filter rules apply on every level as in the flat view.
13. Every path is UTF-8/WTF-8; long paths refused, never cut; names compared by the file system's rule
    (`SalPathEqualOrdinalCI` & co.); case twins kept apart.
14. UI strings in free bundle slots; `IDS_TREE_VIEW` / `IDS_TREE_VIEW_NAME` re-texted with
    `english_fallback`; `.slt` refresh by the run; formal-register pins.
15. PRIVACY.md, help pages and the CHANGELOG `Unreleased` entry change in the same feature.

## Ranked risks

1. **Wrong-file operations on nested rows** (data loss) - 308 `GetPath()` sites and the plug-in
   panel-item contract assume one folder per panel. Highest risk; decides the architecture.
2. **Plug-in file systems and archives in Tree mode** - undefined listing of nested levels; a plug-in
   switching to/from Tree; the "mode change is permanent" rule.
3. **Change notification scale** - non-recursive watches, 64-handle wait limit; stale nested rows or
   a hung start on dead network paths during restore.
4. **Cycles through junctions/symlinks** and huge expansions (memory, UI freeze).
5. **Quick-search array lifetime (244)** - crashes on expand during a search.
6. **Translations** - "Reserved" surviving in 7 languages if `english_fallback` is skipped;
   accelerator collisions; clipped new page.
7. **Configuration page indices** shifting `LastFocusedPage` and the `mode` constants.
8. **Persistence bloat** - an unbounded expanded list per panel and per tab; portable relativisation
   lost if a non-string type is used.
9. **Dark/DPI painting** of guides and chevrons not matching schemes; not drivable at 125-200 %.

## Open questions only the maintainer can decide

- **Q1 - operation model** for rows of nested folders: M1 (panel path follows the focus, selection in
  one folder), M2 (root is the path, rows carry relative paths, every command audited), or M3 (tree
  is a navigation view; commands only on the focused row / refused across folders)?
- **Q2 - root semantics**: is the "root" the panel's path itself (Backspace above it leaves Tree or is
  blocked?), or a separate pinned value that survives navigating elsewhere? Per panel only, or per
  tab too? What happens when the root disappears (removable drive)?
- **Q3 - where Tree works**: disk paths only in v1, or archives / plug-in file systems too? What
  happens when the user enters an archive in Tree mode (fall back to Detailed temporarily, stay flat
  in Tree, refuse)?
- **Q4 - columns**: is Tree name-only (like Brief), or may it show Size/Date like VS Code's
  absence / like Detailed (then template 0's `Flags`/`Columns` and the Views page guards open)?
- **Q5 - keys**: Left/Right/Enter/Backspace/Space behaviour in Tree; expand-all/collapse-all keys;
  is Tree included in Alt + mouse-wheel cycling (today 1..9)?
- **Q6 - glyphs**: GDI-drawn chevrons/guides (no icon-set files), or Fluent/Classic SVG chevrons?
  Indent guides on by default?
- **Q7 - options page placement**: child page under Views (index remap like 312), page at the end,
  or a button on the Views page? Range of the indent setting (e.g. 1-16 characters)?
- **Q8 - privacy/history**: do expanded folders follow *Save history* and *Clear History* (like the
  Git Client's recent list), or are they plain settings like the panel path?
- **Q9 - quick search in Tree**: filter visible rows only, or search the whole subtree?
- **Q10 - plug-ins**: may a plug-in switch a panel into Tree with `SetViewMode(VIEW_MODE_TREE)`, or
  does the core keep refusing it?
