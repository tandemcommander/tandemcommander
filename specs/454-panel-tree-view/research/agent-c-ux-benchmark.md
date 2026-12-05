# 454 panel tree view - UX benchmark (agent C)

Scope: user experience only. This report compares how existing products show a folder structure as an
expandable tree, proposes a keyboard model for a commander panel in tree mode, a list of options, the
"project view / IDE substitute" requirements, known pitfalls, and a recommended v1 definition.
Architecture and code paths are covered by the other analysts and are mentioned here only where they
change what the user sees.

Facts marked *(verified)* were checked against product source or documentation during this research
(sources at the end). Others come from general product knowledge; treat the exact key names as
"to be confirmed" when they matter for a decision.

## 0. What Tandem Commander users already know

Read from the tree (not changed):

- **Alt+1 is free and was always meant for a tree.** View templates 1..10 are bound to Alt+1..Alt+0
  (`CM_ACTIVEMODE_1..10`, `fileswn0.cpp` Alt+digit handler). Template 0 is created as
  `VIEW_MODE_TREE` with the name `IDS_TREE_VIEW` = "Reserved" (`salamdr4.cpp` `CViewTemplates()`),
  and `CFilesWindow::IsViewTemplateValid` refuses index 0 ("tree is not supported yet").
  Brief = Alt+2, Detailed = Alt+3, Icons = Alt+4, Thumbnails = Alt+5, Tiles = Alt+6, Types = Alt+7.
  So the maintainer's Alt+1 lands on the slot Open Salamander reserved, and today the key does nothing.
  The Configuration > Views list shows that slot with the mode name `IDS_TREE_VIEW_NAME` ("Reserved");
  the slot cannot be moved (first two templates are fixed, `SwapItems`).
- **The plug-in API already names the mode**: `VIEW_MODE_TREE 1` in `spl_com.h`, and
  `CSalamanderView::SetViewMode(VIEW_MODE_TREE)` maps to template 0. A plug-in that asks for it today
  gets nothing; once the mode exists, what a plug-in file system (archive, FTP) sees in tree mode
  becomes a compatibility question (see open questions).
- **Existing panel keys** (help page `shortcuts_keyboard.htm`): Left/Right move by column in Brief and
  scroll horizontally in Detailed; Ctrl+Left/Right scroll; Shift+arrows select ranges; Alt+Left/Right
  = directory history back/forward; Alt+Up/Down/Home/End = walk selected items; Ctrl+Shift+Left/Right
  = open the focused item in the other panel; Space = select + compute directory size; Insert =
  select; Backspace / Ctrl+PgUp = parent; Ctrl+PgDn / Enter = go into; Shift+Backspace / Ctrl+\ = root;
  Num +, Num -, Num * = select / unselect / invert by mask; Ctrl+Num +/-/* = all;
  **plain letters start quick search** (feature 244: substring match, the panel shows only matches);
  Alt+letter opens the menu bar.
- **The panel font** metrics are taken in one place (`mainwnd1.cpp`, `GetTextMetrics` -> `FontCharHeight`);
  an average character width for "4 characters" would come from the same `TEXTMETRIC`
  (`tmAveCharWidth`), which is already DPI-scaled because the font is.
- Other related things users know: the directory line (path above the panel, clickable components),
  Ctrl+H hidden files, Ctrl+F12 panel filter, the tab strip (Ctrl+Shift+T), Hot Paths, Ctrl+F3..F6 sort.

## 1. Comparison of existing products

### 1a. Products with files and folders in one expandable tree (closest to the feature)

| Aspect | VS Code Explorer | Directory Opus (expandable folders in the file display) | JetBrains Project tool window | VS Solution Explorer | Zed project panel | Sublime sidebar |
|---|---|---|---|---|---|---|
| Indent per level | `workbench.tree.indent` **8 px**, range 4-40 *(verified)* | indentation in Details/Power modes; no documented size setting | fixed (theme), not a normal setting | fixed, not configurable | `indent_size` px, default 20 (docs commit, 2024) | from theme |
| Indent guides | `renderIndentGuides` none / **onHover** / always *(verified)* | no | yes (thin lines) | no | `indent_guides.show` (always by default) | theme-dependent |
| Expand / collapse keys | **Right** expand (if expanded: go to first child), **Left** collapse (if collapsed: go to parent), **Space** toggle, Enter = select/open *(verified)* | **Alt+Down** expand, **Alt+Up** collapse *(verified)*; users asked for Right/Left (forum) | Right/Left, Num +/- | Right/Left, Num * expand subtree | Right/Left *(verified)* | Right/Left |
| Mouse | single click on row toggles (`expandMode` singleClick, configurable) *(verified)*; Alt+click twistie = recursive | click on the arrow glyph | click twistie, double-click | twistie, double-click | click | click |
| Expand all / collapse all | Collapse All button, **Ctrl+Left** collapse all *(verified)*; no expand-all for folders | no built-in (community script) | Ctrl+Num + / Ctrl+Num - | Collapse All button | **Ctrl+Right / Ctrl+Left** *(verified)* | no |
| Root / "set as root" | workspace folders are roots; no "set as root" | the file display folder is the root; navigate to re-root | project roots; **scopes** (Project, Project Files, Changed Files, custom) | **Scope to This**, "New Solution Explorer View" | worktree roots | project folders |
| Folders first | `explorer.sortOrder` default = folders first; modes mixed, filesFirst, type, modified | follows folder format (folders first by default) | "Folders Always on Top" option | yes | `sort_mode` directories_first *(verified)* | yes |
| Compact single-child chains | `explorer.compactFolders` **true** *(verified)* | no | "Compact Middle Packages", "Flatten Packages" | no | `auto_fold_dirs` **true** *(verified)* | no |
| Excluded / hidden | `files.exclude` (.git, .svn, .hg, .jj, .DS_Store, Thumbs.db) *(verified)*; `explorer.excludeGitIgnore` **false** *(verified)* | hidden/system per filter | "excluded" folders, "Show Excluded Files" | "Show All Files" | `file_scan_exclusions`, `hide_gitignore` | `folder_exclude_patterns`, `file_exclude_patterns` |
| Remember expansion across sessions | yes, per workspace | **options**: remember on back/forward and on refresh *(verified)* | yes | yes (per solution, .suo) | yes | yes |
| Auto-reveal | `explorer.autoReveal` **true**, `autoRevealExclude` = node_modules, bower_components *(verified)* | n/a | "Always Select Opened File"; Select In (Alt+F1) | "Track Active Item" option; Sync with Active Document | `auto_reveal_entries` true *(verified)* | "Reveal in Side Bar" command |
| Type to filter / find | type-to-navigate on by default; Find widget **Ctrl+Alt+F**, mode **highlight** or filter (`defaultFindMode` highlight) *(verified)* | find-as-you-type of the file display | speed search (highlight) | Ctrl+; search (filters, shows ancestors) | file finder separate | none in sidebar |
| Columns in tree mode | no (name + badges) | **yes - all Details columns per row** | no | no | no | no |
| Sticky ancestors | `enableStickyScroll` **true**, max 7 rows *(verified)* | no | yes (newer versions) | yes (VS 2022) | `sticky_scroll` on *(verified)* | no |
| Operations in tree | full: rename, delete, drag, new file/folder in focused folder, copy/paste | **full; copying from several sub-folders asks "Recreate" (keep relative structure) or "Same Folder" (flatten)** *(verified)* | full | full | full | full |
| Collapse behaviour options | - | **clear selection inside a collapsed folder; collapse sub-folders with their parent** (options) *(verified)* | - | - | - | - |

### 1b. File managers with a tree (usually folders only, usually separate from the file list)

| Aspect | Windows Explorer nav pane | Total Commander | Far Manager | Midnight Commander | XYplorer | FreeCommander |
|---|---|---|---|---|---|---|
| Form | separate pane, folders only | **Ctrl+F8**: tree replaces the file list in a panel (folders only); **Ctrl+Shift+F8**: separate tree (one/two/off); Alt+F10 tree dialog | **Ctrl+T**: tree panel (folders only) in one panel; Alt+F10 Find folder *(verified)* | "Tree" listing mode of a panel; Directory tree dialog | separate tree pane; Mini Tree (only visited paths) | per-panel folder tree pane |
| Indent | Win32 TreeView default (~19 px at 100 %), not configurable | TreeView default | box-drawing characters, fixed | box-drawing characters, fixed | Shift+wheel over the tree changes node indent (old release note); "Narrow Tree" | TreeView default |
| Guides | dotted lines in classic style, none in modern | TreeView lines | box-drawing | box-drawing | lines, colourable | TreeView lines |
| Expand keys | Right/Left, **Num * = expand all below**, Num +/- | Right/Left (TreeView), Num * | whole tree always shown (from a cache) | whole tree from a cache | Right/Left, Num * | Right/Left |
| Tree drives the other view | yes - selection navigates the file view | separate tree drives its panel | **yes - focus in the tree panel changes the other panel** | **yes - the other panel follows** | yes | yes |
| Flat / branch view | no | **Ctrl+B** "all files in current dir and subdirs", relative paths, operations work on them | no | no | **Branch View** (flat); expandable folders in the list are a long-standing wish, "on my post-64 list" (developer, forum) | flat view |
| Remember state | "Expand to open folder" option | tree cache files (optional) | tree cache files | tree cache file | yes | yes |

Also relevant as "expand in the list" precedents: **macOS Finder list view** (Right/Left, Option+click or
Option+Right = recursive) and **KDE Dolphin** Details view "expandable folders". Users in the XYplorer
and Directory Opus forums cite exactly these when they ask for the feature.

### 1c. What the benchmark says

1. **Directory Opus is the closest analogue**: a normal file list (with columns, selection and all
   operations) whose folders expand in place. Its option set (remember on refresh and history, clear
   selection on collapse, collapse children with parent, recreate vs flatten when copying from several
   sub-folders) is the list of decisions this feature also has to make.
2. **VS Code / Zed set the modern expectation for keys**: Right/Left expand/collapse and move to
   child/parent; this is now near-universal (Explorer, Finder, Dolphin, JetBrains, VS). Directory Opus
   chose Alt+Down/Up and its users asked for Right/Left.
3. **Commander trees (TC, Far, mc) are folders-only and drive the other panel**; none of them puts files
   in the tree. The project-explorer form (files in the tree) is new for this product category on
   Windows apart from Directory Opus.
4. **VS Code's 8 px is widely considered too tight** (blog posts and forum threads recommend 15-16 px
   plus guides "always"); Zed's 20 px and the Win32 TreeView's ~19 px are the comfortable references.
   The maintainer's "4 characters" is in that comfortable range or slightly above (see section 3).

## 2. Keyboard model proposal (commander panel in tree mode)

Principle: **every key keeps its commander meaning unless the tree gives it an obvious, better one, and
only keys whose current meaning in Brief/Detailed is "move/scroll sideways" change.** A tree panel is one
vertical column, so the sideways keys are free.

| Key | Brief / Detailed today | Tree mode proposal | Note / conflict resolution |
|---|---|---|---|
| Up / Down / PgUp / PgDn / Home / End | move | unchanged, over visible rows | - |
| **Right** | next column / scroll right | **collapsed folder: expand; expanded folder: go to first child; file: nothing** | VS Code / Explorer / Zed rule |
| **Left** | previous column / scroll left | **expanded folder: collapse; otherwise: go to parent row** | same |
| Ctrl+Left / Ctrl+Right | scroll horizontally | **keep: horizontal scroll** (deep trees with long names need it) | VS Code uses Ctrl+Left for collapse-all; we do not, to keep the commander meaning |
| **Alt+Shift+Right** | (unused) | **expand the focused folder recursively** (with limits, see 5) | free today; DOpus' Alt+Down/Up are taken here (walk selected items) |
| **Alt+Shift+Left** | (unused) | **collapse the focused folder and all below**; on a top-level row: collapse the whole tree | VS Code "collapse all" equivalent |
| Enter | open file / go into folder | **file: open (unchanged). folder: toggle expand** | VS Code, Explorer nav pane. "Go into" remains on Ctrl+PgDn (see re-root). Archive: open question |
| **Ctrl+PgDn** | go into focused folder | **re-root the tree at the focused folder** ("Scope to This") | keeps "go into" meaning: the panel's root moves down |
| **Backspace / Ctrl+PgUp** | parent directory | **focus the parent row; on a top-level row, re-root one level up** (old root stays expanded and focused) | keeps "go up" meaning; nothing is lost because expansion is remembered per root |
| Shift+Backspace / Ctrl+\ | drive root | re-root at the drive root | rarely wanted in a project; keep for consistency |
| Space | select + directory size | **unchanged (select)** | VS Code uses Space to toggle; commander users rely on Space selection. Not changed |
| Insert, Shift+arrows, Num +/-/*, Ctrl+A | selection | unchanged over visible rows | Explorer's Num * (expand all) is **not** adopted - it is "invert selection" here |
| Alt+Up / Alt+Down / Alt+Home / Alt+End | walk selected items | unchanged | conflicts with Directory Opus keys; we keep ours |
| Alt+Left / Alt+Right | history | unchanged; history entries include root changes | - |
| Letters (quick search) | substring filter (244) | **filter the loaded rows; a match keeps its ancestors visible** | VS Code filter mode, VS Solution Explorer search. Hidden collapsed content is not searched in v1 |
| Ctrl+Shift+Left/Right | open focused item in the other panel | unchanged - **this becomes the "show this folder's contents next to the tree" key** | the TC/Far/mc "tree drives the other panel" pattern, by key, without a mode |
| Alt+1 | (nothing) | switch the active panel to tree mode | Alt+2/Alt+3 go back |
| New command (menu + configurable key) | - | **Set tree root here / Reveal path / Collapse all / Expand all / Show excluded** | proposed default for "reveal the other panel's path in this tree": none in v1 (menu only); candidates later |

Mouse: click on the twisty toggles; Alt+click on the twisty = recursive; click on the name = focus and
commander selection rules (Ctrl/Shift); **double-click a folder = toggle** (not "go into" - that would
throw the user out of the tree); double-click a file = open. Wheel unchanged.

## 3. Options worth offering

### "4 characters" on screen

- Define the unit as the **average character width of the panel font**: `tmAveCharWidth` of the
  font the panel draws with (the same `GetTextMetrics` call that sets `FontCharHeight`). Indent per level
  = `round(N * tmAveCharWidth)`, N = 4 by default.
- The panel font is already created for the current DPI, so the indent scales with DPI and with the
  user's font choice without extra code; recompute whenever the panel font is recreated (font change,
  per-monitor DPI change).
- Expected size at 100 % with the default UI font: about 6-7 px per character, i.e. **~24-28 px per
  level** - three times VS Code's 8 px, slightly more than Zed (20) and the Win32 TreeView (~19). At 150 %
  about 36-42 px.
- Floor: never less than the small icon width (16 px scaled) + 2 px, so a child's icon always starts to
  the right of its parent's icon; otherwise the hierarchy is unreadable with icons on.
- Store the setting in **characters, not pixels** (stable across monitors and fonts); allowed range
  1-12; show it in Configuration as "Indentation per level: [4] characters".

### v1 options

| Option | Default | Why |
|---|---|---|
| Indentation per level (characters) | **4** | maintainer's request |
| Indent guides: none / always / focused branch only | **always** (faint, scheme colour; the focused item's guide stronger) | VS Code's "onHover" does not suit a keyboard product; "always" is what users switch to |
| Folders before files | on (as in the other views) | universal default |
| Exclude masks (tree only), e.g. `node_modules;.git` | **empty** (see 4) with a "show excluded" toggle | a file manager must not silently hide by default |
| Hidden/system files | follow Ctrl+H | consistency |
| Remember expanded folders per root across sessions | **on** | the core of the project feel |
| Root per panel (and per tab) | current path when Alt+1 is pressed | - |
| Double-click on a folder: toggle / go into (re-root) | toggle | stays in the tree |
| Recursive-expand limit | e.g. 5,000 rows or 2 s, then stop with a message | protects against huge trees |

### Later options

- Columns (Size, Date, Attributes) in tree mode from the view template - the Directory Opus model;
  valuable for a file manager, but only if the Detailed renderer can be reused cheaply (see 6).
- Sticky ancestor rows (VS Code / Zed / JetBrains), max N rows.
- Compact single-child chains (`a/b/c` on one row) - default **off** for a file manager (VS Code and Zed
  default on; keyboard and selection on a compound row are confusing).
- `.gitignore` awareness (hide or dim ignored items), git status colours.
- Folders-only tree (TC/Far form) for users who want a navigation tree.
- Linked panels: the other panel follows the tree's focused folder (Far/mc/TC separate tree).
- Twisty style: chevrons (Fluent set) vs +/- boxes with dotted lines (Classic set).
- Expand on drag-over (spring-loaded folders).
- Clear selection in a collapsed folder / collapse children with parent (Directory Opus options);
  proposed fixed behaviour for v1 instead: **children collapse with parent but their state is
  remembered; selection inside a collapsed folder is cleared** (no hidden selected items that an
  operation would silently include - same spirit as feature 244's rule that hidden items are never
  touched).

## 4. Project / IDE-substitute use

What makes a tree feel like a project explorer (from VS Code, JetBrains, VS, Zed):

| Need | v1? | Notes |
|---|---|---|
| **Stable root** that does not move when the user works inside it | **must** | root changes only by explicit commands (Set root, Ctrl+PgDn, Backspace at top, navigation outside the root) |
| **Expansion remembered** per root across refresh, mode switch (Alt+3 and back), tab switch and restart | **must** | without it every return costs many keystrokes; Directory Opus made it an option, VS Code just does it |
| **Focus kept on refresh** (by path, then next sibling, then parent) | **must** | the most visible failure of naive trees |
| **Reveal a path**: Change directory (Shift+F7), Hot Paths, history, Ctrl+. inside the root expand ancestors and focus the target instead of leaving tree mode | **must** | the commander equivalent of auto-reveal |
| Exclude masks (node_modules, .git, bin/obj, .vs) | v1 as a plain option, empty default | `.git` is already hidden on Windows (hidden attribute) and follows Ctrl+H; `node_modules` needs a mask; VS Code itself shows node_modules but excludes it from reveal and search |
| Quick open (fuzzy file name over the whole root, like Ctrl+P) | later | needs a background index; Find (Alt+F7) covers it meanwhile |
| Auto-follow the other panel / viewer | later | "Linked panels" option |
| Several roots (multi-root workspace) | later | Hot Paths / tabs cover switching projects |
| Named projects (root + excludes + expansion) | later | could ride on Hot Paths: a hot path opened in tree mode restores its root |
| .gitignore / git status | later | the Git Client plug-in already exists; integration is its own feature |
| Sticky scroll | later | high value for deep source trees, moderate cost |

Navigation outside the root: re-root at the target and push the old root to history (Alt+Left
returns, with its expansion). Alternative: leave tree mode. Re-rooting keeps the mode the user chose.

## 5. Pitfalls known from these products

- **Huge folders / expand-all explosions.** VS Code trees are virtualised and lazy (data tree loads
  children on expand); VS Code collapse-all once took 30 s in large views before the tree rewrite
  (VS Code wiki). Rules: list a folder only when it is expanded; recursive expand stops at a row/time
  limit, can be cancelled with Esc, and never follows reparse points.
- **Junctions / symlinks / cycles.** Expanding `Application Data` style junctions or a link to an
  ancestor loops forever. Explicit single expand of a link is fine (user intent); recursive expand
  skips links; a folder whose identity equals an ancestor's (`salsamefile.h`) is shown but not
  expandable, with a marker.
- **Slow and offline locations** (network shares, sleeping disks). Expanding must show a "loading" row
  or the existing wait window and be cancellable; a failed expand shows an error row, not a modal box
  per folder; remembered expansion of an unreachable path must not block startup.
- **Refresh losing position.** Change notifications from many expanded folders (or one recursive watch
  on the root) trigger reloads; rebuild must keep focus, scroll offset, expansion and selection by path.
  Collapsing a folder that contains the focused item moves focus to that folder.
- **Auto-expand surprises.** VS Code's auto-reveal is the most complained-about default
  (`autoRevealExclude` exists because revealing into node_modules expands thousands of rows); Explorer's
  "expand to open folder" jumps the pane. In v1 reveal only on explicit navigation, never on background
  events.
- **Hidden selected items.** Selection inside collapsed folders makes Delete act on things the user
  cannot see. Clear it on collapse (or forbid it), consistent with 244.
- **Operations on a cross-folder selection.** Directory Opus had to add "Recreate vs Same Folder" when
  copying items selected in several sub-folders; Total Commander's branch view uses relative names. A
  tree panel inherits this question the moment Shift+Down crosses a folder boundary.
- **"Current directory" ambiguity.** F7 (new folder), Shift+F4 (new file), the command line's working
  folder, and F5/F6 from the other panel (target) all need one folder. VS Code uses "the focused folder,
  or the focused file's parent". Commander muscle memory (in Detailed the focused folder is a child of
  the current folder) suggests "the focused item's parent". Proposal: **the working folder is the parent
  of the focused row**, i.e. tree mode behaves like Detailed view of the focused item's folder; the
  directory line shows that folder so the user always sees the target. To create inside a folder, step
  into it (Right). This is the main open question.
- **Long, deep paths.** Indentation eats width; with 4 characters per level a 10-level path loses ~260 px.
  Needs horizontal scroll (Ctrl+Left/Right kept), and names are never cut (standing rule 097/098/101):
  show ellipsis only at a whole character, full name in the tooltip.
- **Mode switching cost.** Alt+1 on a folder with many sub-folders must open instantly: show only the
  root's children (plus remembered expansion, loaded lazily) on first switch.
- **Dark theme and icon sets.** Twisty glyphs and guides must follow the scheme colours and the active
  icon set (Fluent + dark variant, Classic untouched); probes must check painted pixels (rule 407).

## 6. Recommended v1 UX definition

- **Alt+1** switches the active panel to *Tree* (template slot 0, renamed from "Reserved" to "Tree");
  Alt+2/Alt+3 return; the mode is per panel and remembered like other view modes.
- The **root** is the panel path at the moment of switching; each panel and tab keeps its own root.
  Commands: *Set tree root here*, Ctrl+PgDn on a folder = re-root into it, Backspace at a top-level row
  = re-root one level up; navigation to a path inside the root reveals it, outside re-roots (history
  remembers the previous root).
- Rows: folders first, then files, sorted by the panel's sort; icons as in Brief/Detailed; name only in
  v1 (columns later, unless Detailed drawing can be reused at low cost).
- **Indent = 4 x average character width of the panel font** (DPI-scaled, minimum icon width + 2 px),
  configurable 1-12 characters; **indent guides always on**, faint, focused branch emphasised; chevron
  twisties from the icon set.
- Keys: Right expand / first child; Left collapse / parent; Enter on a folder toggles, on a file opens;
  Alt+Shift+Right recursive expand (limited, Esc cancels, never through links); Alt+Shift+Left collapse
  subtree / all; everything else keeps its commander meaning (Space/Insert selection, Num keys,
  Alt+arrows, Ctrl+Left/Right scroll, Ctrl+Shift+Left/Right to the other panel).
- Mouse: twisty click toggles, Alt+click recursive, double-click folder toggles.
- Quick search filters loaded rows and keeps matching rows' ancestors visible.
- Expansion state is remembered per root (refresh, mode switch, tab switch, restart); focus is kept by
  path on refresh; selection inside a collapsing folder is cleared.
- Exclude masks option (empty by default) + toggle to show excluded; hidden files follow Ctrl+H.
- Working folder for F7, Shift+F4, command line and as copy target = parent of the focused row, shown
  in the directory line (subject to the maintainer's answer below).
- Disk paths only in v1; on archives and plug-in file systems the Tree template falls back to Detailed
  (or is disabled) - see open questions.
- Persisting expanded paths is "a change to what is stored" - `PRIVACY.md` must be updated in the same
  change (standing rule); the data lives under the configuration root (portable edition: its hive).

## 7. Open questions for the maintainer

1. **Working folder**: when the focus is on a folder row, does F7 create the new folder *next to* it
   (commander habit, proposed) or *inside* it (VS Code habit)? Same question for the copy target when
   the other panel copies into the tree panel.
2. **Enter on a folder**: toggle expansion (proposed) or re-root into it (commander "go into")?
3. **Selection across folders**: may Shift+Down select items in different sub-folders and then copy/
   move/delete them together? If yes, does copying recreate their relative structure (Directory Opus
   "Recreate") or flatten them? Proposed v1: allowed for Delete; for Copy/Move recreate relative paths -
   or restrict v1 selection to one folder.
4. **Archives and plug-in file systems** (ZIP, FTP, Network): tree mode there in v1, fallback to
   Detailed, or Alt+1 disabled? And is Enter on an archive in the tree "open the archive" (leaves tree)?
5. **Default exclude masks**: empty (proposed, a file manager shows everything) or VS Code-like
   (`.git;node_modules` hidden)?
6. **Columns** (Size/Date) in tree mode in v1, or name only?
7. **Indent guides** default: always (proposed) or off?
8. **Navigation outside the root**: re-root (proposed) or leave tree mode? Should an explicitly set
   root be "pinned" so that it never moves except by *Set tree root*?
9. **Linked panels** (other panel shows the tree's focused folder, as in Far / mc / TC separate tree) -
   wanted later, or never?
10. **Recursive expand key**: Alt+Shift+Right/Left acceptable, or another pair?
11. Should **files be optional** in the tree (folders-only tree, TC/Far form) already in v1?

## Sources

- VS Code tree settings (indent 8, 4-40; renderIndentGuides onHover; expandMode; defaultFindMode
  highlight; typeNavigationMode; enableStickyScroll true, max 7):
  [listService.ts](https://raw.githubusercontent.com/microsoft/vscode/main/src/vs/platform/list/browser/listService.ts)
- VS Code tree keybindings (Right/Left/Space/Ctrl+Left/Enter/Ctrl+Alt+F):
  [listCommands.ts](https://raw.githubusercontent.com/microsoft/vscode/main/src/vs/workbench/browser/actions/listCommands.ts)
- VS Code explorer settings (autoReveal, compactFolders, excludeGitIgnore, files.exclude,
  autoRevealExclude): [files.contribution.ts](https://raw.githubusercontent.com/microsoft/vscode/main/src/vs/workbench/contrib/files/browser/files.contribution.ts)
- VS Code tree performance note: [Lists And Trees wiki](https://github.com/microsoft/vscode/wiki/Lists-And-Trees)
- Opinions on VS Code's indent: [meziantou.net](https://meziantou.net/improve-the-tree-view-settings-in-visual-studio-code.htm),
  [rolias.github.io](https://rolias.github.io/2020/01/08/VS-Code-File-Explorer-Indent-Level),
  [Cursor forum](https://forum.cursor.com/t/folder-structure-panel-needs-indent-guides-and-possibly-larger-indents/17895)
- Directory Opus: [Expandable Folders](https://chaoses-ib.gitbook.io/directory-opus/manual/basic_concepts/expandable_folders),
  [Folder Expansion preferences](https://chaoses-ib.gitbook.io/directory-opus/manual/preferences/preferences_categories/file_displays/folder_expansion),
  [forum: right arrow to expand](https://resource.dopus.com/t/right-arrow-to-expand-expandable-folders/47064)
- Zed: [project panel](https://zed.dev/docs/project-panel.md), [docs commit (indent_size 20)](https://git.secluded.site/zed/commit/e004a573fdd0e2d8fb6cf3d17eda3987881db80c),
  [all settings](https://zed.dev/docs/reference/all-settings.html)
- XYplorer: [forum thread on expand/collapse in the list](https://www.xyplorer.com/xyfc/viewtopic.php?p=202088),
  [XYplorer (Wikipedia)](https://en.wikipedia.org/wiki/XYplorer)
- Total Commander: [separate trees (forum)](https://ghisler.ch/board/viewtopic.php?p=421767)
- Far Manager keys: [Far 3 cheat sheet](https://cheatography.com/alexzaitzev/cheat-sheets/far-3)
- Midnight Commander: [mc(1) Directory Tree](https://manpages.debian.org/unstable/mc-data/mc.1.en.html)
- Repository: `src/salamdr4.cpp` (`CViewTemplates()`), `src/fileswn2.cpp` (`IsViewTemplateValid`),
  `src/fileswn0.cpp` (panel keys), `src/plugins/shared/spl_com.h` (`VIEW_MODE_TREE`),
  `src/lang/texts.rc2` (`IDS_TREE_VIEW` "Reserved"), `src/mainwnd1.cpp` (panel font metrics),
  `help/src/hh/salamand/shortcuts_keyboard.htm`, `basicwork_qsearch.htm`.
