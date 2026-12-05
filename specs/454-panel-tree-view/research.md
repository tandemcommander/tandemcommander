# 454 panel tree view - consolidated research (specify phase)

Four independent analysts read the tree at `151a37c5` (nothing built or run) and wrote:

| Report | Angle |
|--------|-------|
| [research/agent-a-core-architecture.md](research/agent-a-core-architecture.md) | panel data model, drawing, integration options, path vs root, change notifications, performance |
| [research/agent-b-commands-semantics.md](research/agent-b-commands-semantics.md) | every panel command in a multi-folder view, data-loss sites, selection model, navigation, archives |
| [research/agent-c-ux-benchmark.md](research/agent-c-ux-benchmark.md) | VS Code, Visual Studio, JetBrains, Zed, Explorer, Directory Opus, XYplorer, TC, Far, mc; keys, options, pitfalls |
| [research/agent-d-crosscutting.md](research/agent-d-crosscutting.md) | configuration storage, upgrade/downgrade, configuration UI, icons/Dark/DPI, plug-in API, robustness, testability, public surfaces |

This file is the single conclusion. Where the reports agree it states the decision; where they
differ it states both sides and who decides. `/speckit-plan` extends it; the reports stay as evidence.

## 1. Facts all four confirmed

- **The slot exists and has always been reserved.** View template 0 is created as `VIEW_MODE_TREE`
  (`salamdr4.cpp:800`) with the name "Reserved" (`texts.rc2:970/973`, human translations in every
  language). Alt+1 (`CM_ACTIVEMODE_1`, `resource.rh2:532`) already reaches index 0 and is reserved
  for the core (`keyboard.cpp:246`), so no plug-in can own the key. It does nothing today because
  ~8 guards refuse slot 0 (`IsViewTemplateValid` `fileswn2.cpp:1113`, `SelectViewTemplate` `:1128`,
  Alt+wheel cycling `:1085-1103`, View menu `mainwnd3.cpp:1343`, tab-record clamp
  `saltabs.cpp:32` + its saltests, Views-page column guards `dialogs4.cpp:1171/1222/1252`,
  plug-in `SetViewMode`). They must all change together.
- **No configuration migration is needed** as long as Tree's default columns are "name only":
  `Mode` is never stored, the name is re-read from resources, stored `Flags` are 0. An older build
  reading view 0 falls back to Detailed without an error (downgrade safe); an older build drops
  unknown tab-level values when it saves.
- **Plug-ins**: `VIEW_MODE_TREE` = 1 has been in the public header (`spl_com.h`) forever; every
  plug-in in the tree only tests `== VIEW_MODE_DETAILED` to add columns, so they see "not
  Detailed" and add none. FTP, Folders and RegEdit force Detailed with `SetViewMode` - that would
  throw a panel out of Tree. A contract should state what panel-item functions mean in Tree mode;
  anything new is append-only (interface 111 -> 112).
- **The panel contract is "one folder".** ~308-360 `GetPath()` sites join "panel path + name";
  248 sites use the dirs-first index arithmetic (`index < Dirs->Count` = folder, `..` = row 0).
  Name-keyed helpers (`UnselectItemWithName`, `Reselect`/`StoreSelection`, `NextFocusName`) find
  the *first* item of a name (feature 163's trap).
- **The top risk is data loss**: a nested row reaching a "panel path + name" site while the panel
  path is the root targets a *different, existing* same-named file at the root (`README.md`,
  `Makefile`). B lists 14 such sites (delete, recycle bin, rename, Renamer plug-in, command line,
  user menu, drop target, F4 editor). Every analyst ranks this first.
- **Change watching**: one non-recursive watch per panel (`snooper.cpp:587`), no changed path
  reported, a 64-handle wait. One watch per expanded folder does not scale; a recursive watcher
  that reports the changed path exists in the Git Client and Markdown Viewer plug-ins.
- **Performance**: feature 244 measured ~335 ms to lay out 100,000 names. Folders must be listed
  lazily (on expand), recursive expansion needs a row/time limit and Esc, icons for paths over
  `MAX_PATH` are simple.
- **Configuration UI**: the Views and Panels pages are full (controls reach y = 229-230 of 231 DLU).
  A new page shifts `LastFocusedPage` and hard-coded page numbers (remap as in 312's
  `SalCfgPageIndexFrom311`).
- **Accessibility**: the core panel exposes nothing to screen readers today; keyboard-only use must
  be complete, no Narrator promise.

## 2. Decisions the analysts agree on (adopted in the spec)

| Topic | Decision | Agreed by |
|-------|----------|-----------|
| Activation | Alt+1 = slot 0 renamed "Tree"; Alt+2.. return; View menu, view drop-down and Alt+wheel include it | A, B, C, D |
| Layout | The Detailed layout (header, columns, horizontal scroll, Dark painting) with tree behaviour keyed on the template's mode, not a new layout enum (avoids 147 Brief/Detailed branches) | A, D |
| Columns | Configurable on the Views page like any template; default **name only** (keeps stored `Flags` = 0, no migration) | A, C, D |
| Locations | **Disk only** in v1 (local, removable, network). Archives and plug-in file systems show Detailed while the panel keeps Tree as its choice; returning to disk restores the tree. Plug-ins cannot switch a panel into Tree. Archive tree = later (whole archive already in memory) | A, B, C, D |
| Root | The panel path **is** the root (title, directory line, history, command line, saved location keep their meaning). Expanding never changes the panel path or adds history. The root is remembered per panel and per tab, across restarts | A, B, C |
| Root changes | Explicit only: Ctrl+PgDn / "Set as tree root" on a folder; Backspace on a top-level row = re-root one level up, old root stays expanded and focused; navigation to a path **inside** the root reveals it (expand ancestors, focus); a path **outside** re-roots (history entry) | A, B, C |
| Keys | Right: expand / first child. Left: collapse / parent row. Enter and double-click on a folder: toggle; on a file: open. Alt+Shift+Right: recursive expand (limited, Esc, never through links). Alt+Shift+Left: collapse subtree / all. Everything else keeps its commander meaning (Space/Insert/Num selection, Ctrl+Left/Right scroll, Alt+arrows, Ctrl+Shift+Left/Right to the other panel) | B, C (A compatible) |
| Indentation | Unit = average character width of the panel font (DPI and font follow automatically); default **4**, range **1-12**; floor = small icon width + 2 px; stored in characters | C, D |
| Guides | Indent guides on by default (faint, scheme colour), option none/always | C |
| Expansion state | Lazy listing; remembered per root across refresh, mode switch, tab switch, restart; focus kept by path (then next sibling, then parent); stored relative to the root, capped, an entry that does not fit dropped whole, never cut | A, C, D |
| Collapse and selection | Collapsing a folder clears the selection inside it (no hidden selected items - the 244 principle) | B, C |
| Links and cycles | Reparse folders expand only on an explicit user action, never by recursive expand or restore; a folder whose identity equals an ancestor's is not expandable | A, C, D |
| Unreadable folders | Inline marker on the row, no modal box per folder (and none during a restore at start) | C, D |
| Quick search | Filters the loaded rows and keeps a match's ancestors visible; rule 244 holds for every expand/collapse/refresh | A, C, D |
| Exclusion | An exclusion-mask option (empty by default) with a "show excluded" toggle; hidden/system follow the existing setting | C |
| Command line | Working folder = root; inserting the focused name inserts its path relative to the root | B |
| Compare directories | Disabled in Tree mode in v1 | B |
| Privacy | Stored root + expanded folders are "a change to what is stored": `PRIVACY.md` in the same change; storage through `SalCfgBaseKey()` as strings (portable relativisation works) | C, D |
| Strings | `IDS_TREE_VIEW` / `IDS_TREE_VIEW_NAME` re-texted with `english_fallback` (else 7 languages keep "Reserved", 245 trap); new strings in free bundle slots; `.slt` refresh by the run | D |

## 3. Where the analysts differ

### 3.1 How commands reach the right file (plan decision - decided in §8 D1: root-relative names)

- **A - root-relative names (N1)**: tree rows sit in the panel's arrays with `Name` = path relative
  to the root (`src\app\main.cpp`) and a display permutation (`RowToItem`). Every "panel path +
  name" site is right without change; sites that treat `Name` as one component (drawing, `Ext`,
  rename, copy target name, highlight masks, sort keys) must take the last component. A mistake
  shows as an oddity, not a wrong file. Plug-ins that treat `Name` as a component would see a path.
- **B - command-time one-folder projection**: while a command runs, the panel shows the engine a
  classic one-folder panel (path = the selection's folder, arrays = that folder's listing), the
  pattern 244 uses; a fail-closed guard at each engine entry refuses to run in Tree without it.
  Engine, plug-ins and safety checks (098/099/103/107) stay unchanged; B rejects N1 because rename
  and copy-target naming would break.
- **D** frames the same choice as M1/M2/M3 and requires only that the choice be stated with a probe
  proving a same-name file at the root survives.

The spec fixes the **outcome** (FR-030: a command acts on exactly the item shown, never on a
same-named item elsewhere; SC-003 probe). `/speckit-plan` picks the mechanism, weighing A's
"visible oddity, never a wrong file" against B's "engine unchanged".

### 3.2 Where new items go (maintainer's decision - decided in clarify: into the focused folder, or the focused file's folder)

B: into "the focused folder, or the focused file's folder" (VS Code). C: next to the focused row,
i.e. its parent (commander habit). Affects F7, new file, paste, drop on empty space, and the target
when the other panel copies into a tree panel.

### 3.3 Cross-folder selection (maintainer's decision - decided in clarify: one folder only in v1)

B recommends one-folder selection for v1 (every command has one source folder; plug-ins and
name-keyed helpers stay correct) and cross-folder later through the existing drop/paste engine
(`BuildScriptMain2`) with structure-preserving targets. C would allow it for Delete and recreate
relative paths for Copy/Move. Flattened cross-folder **Move** can destroy a file (the second
same-named file overwrites the first after it already left its source) - both agree it must
never be flat.

## 4. Ranked risks (merged)

1. Wrong-file operations on nested rows (data loss) - decides the architecture (3.1).
2. Name-keyed selection/focus helpers keeping or picking the wrong row (163 class).
3. Plug-ins: panel-item getters, `SetViewMode` from FTP/Folders/RegEdit, `GetViewMode` = 1.
4. Change-notification scale and stale nested rows; a hung start on a dead network root.
5. Junction/symlink cycles and huge recursive expansions (memory, UI freeze).
6. Quick-search array lifetime (244) on expand/collapse/refresh.
7. Display-row vs item index confusion in the list box, keyboard, range and drag-box selection.
8. Translations ("Reserved" surviving), configuration page index shift, full dialog pages.
9. Persistence bloat (expanded set per panel and per tab), portable relativisation.
10. Dark/DPI painting of chevrons and guides (pixel-checked, rule 407; Classic set not restyled, 416).

## 5. Testability (from A, B, D)

- Pure rules for a header under `src/common/` with saltests: row flattening and depth, indent
  pixels from characters and font, reveal-vs-re-root (path prefix by whole components,
  `SalPathHasPrefixOrdinalCI`), the "one folder?" test of a selection, the folder new items go to,
  expanded-set serialisation (relative, capped, whole entries), the clamp of view 0 in tab records.
- GUI probes on the hidden desktop: Alt+1 shows the tree; same-name file at the root survives
  F8 / Shift+F6 / F4 on a nested row (the key row); restart restores root, expansion, focus; reveal
  from Change Directory; junction cycle; unreadable folder; archive fallback and return; Dark pixels
  of chevrons and guides; indent at 100/150/200 % (D lists 20 rows).
- Owed to a person: real keyboard and mouse feel, drag and drop, network share behaviour.

## 6. Questions for the clarify phase

The maintainer decided (2026-12-05) that contested points and further details are settled in the
mandatory `/speckit-clarify` phase, with as many questions as needed.

**Resolved in the clarify session of 2026-12-05** (20 answers, spec section *Clarifications*):
every point below was answered with the recommended option except the expander (point 9), where the
maintainer chose chevrons (› / ⌄) in **both** icon sets. Point 18 (plug-ins) stayed with the
consensus (FR-004) and point 10 (indent range 1-12) with the assumption; the mechanism of 3.1 is
the plan's. Added in clarify: each tab remembers expansion and focus for its last **10 roots**; the
recursive-expansion limit is **5,000 rows**; tree options on a **new Configuration page** "Tree View".

The list as it was put to the clarify phase:

Marked in the spec:

1. **Q1 - selection across folders** (FR-032, US2 #6): one folder only in v1, or cross-folder with
   copy/move keeping relative paths (never flat for Move)?
2. **Q2 - where new items go** (FR-033, US2 #5): inside the focused folder / the focused file's
   folder (VS Code), next to the focused row (commander habit), or the root? Same for the copy/move
   target when the other panel is a tree.
3. **Q3 - privacy** (FR-042): do stored roots and expanded folders follow *Save history* /
   *Clear history*, or are they plain settings like the panel path?

Adopted as assumptions or consensus, to confirm:

4. Enter / double-click on a folder toggles (vs. go into / re-root).
5. Root semantics: the panel path is the root; Backspace at the top re-roots up; no separate pinned
   root. Should an explicitly set root be pinned so that only *Set as tree root* moves it?
6. Navigation outside the root re-roots (vs. leaving Tree).
7. Keys: Right/Left, Alt+Shift+Right/Left for recursive expand/collapse; Space stays selection;
   Tree included in Alt + mouse-wheel cycling.
8. Columns: configurable, default name only (vs. Size/Date by default).
9. Indent guides on by default; chevrons drawn by the program vs. icon-set files (Fluent + dark).
10. Indent range 1-12 characters; floor = one small icon.
11. Exclusion masks empty by default (vs. `.git;node_modules`).
12. Quick search: loaded rows with ancestors kept (vs. searching collapsed content too).
13. Command line: Ctrl+Enter inserts the root-relative path (a change from the classic panel).
14. Compare directories disabled in Tree.
15. Archives: Detailed fallback (vs. Alt+1 refused there); Enter on an archive row leaves the tree?
16. Where the tree options live in Configuration (new page with index remap, or Views page button).
17. Recursive-expansion limit (rows / time) and its message.
18. Plug-ins: refuse `SetViewMode(VIEW_MODE_TREE)`; what `GetViewMode` reports in Tree; contract.
19. Root and expansion per panel **and** per tab (vs. per panel only).
20. Directory line shows the root and the info line the focused row's relative path (vs. the
    directory line following the focused row's folder).

## 7. Later (not v1)

Archive trees; plug-in file systems; cross-folder operations (if Q1 = one folder); sticky ancestor
rows; compact single-child chains (default off); `.gitignore`/git status; quick open over the root;
linked panels (other panel follows the tree's folder); folders-only tree; spring-loaded folders on
drag; several roots.

## 8. Plan decisions (`/speckit-plan`, autonomous run)

Each entry: Decision / Rationale / Alternatives considered.

**D1 - Mechanism for FR-030 (resolves 3.1): root-relative names + display permutation (A/N1),
with a one-folder `TreeScope` for engine entries that need "parent + children".**
- Decision: tree rows are ordinary items of `Dirs` / `Files` (dirs first, `..` at 0) whose `Name`
  is the path relative to the root. A permutation `row <-> item` orders them as a tree and is
  applied only at the list box boundary (`CFilesBox` paint, rect, hit test, ensure-visible) and in
  the tree's own keyboard navigation. Sites that need one component take it from
  `TreeLastComponent()`; sites that need one parent folder + child names (shell context menu,
  clipboard, drag-out, pack, copy/move target naming) use `TreeScope` = the selection's single
  folder (FR-032 guarantees there is one).
- Rationale: every one of the ~300 "panel path + name" sites is then right *without change* - the
  data-loss class (risk 1) disappears by construction instead of by a guard at each entry; a site
  that is missed shows an odd name (`sub\a.txt`), never a wrong file. Name-keyed helpers
  (`NextFocusName`, `Reselect`, the refresh merge, tab selection) stay correct because relative
  names are unique in the panel (risk 2). The panel path stays the root (title, history, command
  line, saved location keep their meaning).
- Alternatives: B (swap the panel to a one-folder projection while a command runs) - rejected: a
  modal dialog of the command repaints the panel from the projected arrays, the permutation would
  not match, and every engine entry would need a guard that fails closed; a missed entry is a
  wrong-file operation. A separate tree control (agent A option 3) - rejected: duplicates the
  panel (selection, colours, icons, QF, commands).

**D2 - "Tree chosen" vs "tree active".** `ViewTemplate == &Items[0]` means the panel shows the
tree; it is only possible on disk. Entering an archive or plug-in FS with Tree chosen switches the
panel to Detailed (template 2) and sets `TreeWanted`; returning to disk with `TreeWanted` selects
template 0 again (FR-003, FR-023). `GetViewTemplateIndex()` for persistence and tabs reports 0
while `TreeWanted`. Plug-ins see `VIEW_MODE_DETAILED` in archives (they never run in a disk tree).

**D3 - Keep `..` in Tree.** Row 0 stays `..` (dirs-first index model, up-dir detection in ~40
sites). Backspace / Ctrl+PgUp follow FR-020 (parent row; on a top-level row re-root up). Recorded
in the spec Assumptions.

**D4 - Sorting.** `Dirs` / `Files` stay sorted by the panel's normal sort on the whole relative
name (the refresh merge and name lookups rely on a stable order). The display order is computed
separately: children grouped by parent, siblings ordered with the panel's comparator applied to
shallow copies whose `Name` points to the last component; then depth-first (`..`, then per folder:
its folders each followed by its subtree, then its files). Rebuilt after read, sort, expand,
collapse and quick search.

**D5 - Reading.** `ReadDirectory` reads the root as today, then every expanded folder whose
ancestors are all expanded and loaded (breadth-first, by relative path), with the same per-item
rules (filters, hidden, icons, associations). One shared item builder serves both. A folder that
cannot be listed keeps its row with an "unreadable" mark (no message box). Reparse folders are not
read by a recursive expand or a restore, only on an explicit expand (FR-015); a folder whose
file identity equals an ancestor's is never expandable.

**D6 - Change watching.** While the tree shows at least one expanded folder, the snooper watches
the root with `bWatchSubtree = TRUE` (one handle per panel, as today); otherwise non-recursively
as today. A change refreshes the panel, which rereads the root and the expanded folders and
restores focus, scroll, expansion and selection by relative path (FR-038).
- Rationale: one handle keeps the 64-handle wait intact.
- Alternative: a handle per expanded folder - rejected (does not scale, 64-handle limit).
- Alternative: `ReadDirectoryChangesW` path filtering - deferred (more machinery, measured need
  first).

**D7 - Persistence (FR-022, FR-041, FR-042).**
- `View` keeps a template that 0.4.0 knows (2 = Detailed while Tree is chosen).
- A new `Tree` DWORD = 1 marks Tree.
- A new `Tree State` string holds the LRU of up to 10 roots. Each holds the expanded relative
  paths and the focused relative path.
- It is written only while *Save history* is on, and erased by *Clear History*.
- It is capped at 32 KiB; an entry that does not fit is dropped whole.

**D8 - Configuration page.** "Tree View" is inserted right after "Views" (index 14).
- A remembered page index from a configuration without the tree values is mapped
  (`SalCfgPageIndexFrom453`: >= 14 -> +1), as 312 did.
- The hard-coded page numbers of the dialog's modes move with it.

**D9 - Indent.** `indentPx = max(N * FontCharAvgWidth, IconSizes[ICONSIZE_16] + 2)` with
`FontCharAvgWidth` = `tmAveCharWidth` of the panel font, measured where `FontCharHeight` is.
DPI and font changes follow automatically (SC-002). The chevron box is one small-icon width
left of the icon at every depth (top level included); `..` has none.

**D10 - Selection confined to one folder (FR-032).** `SetSel` stays generic. The tree enforces the
rule at the entry points:
- Insert, Space, the Shift ranges, `+` / `-` / `*`, Ctrl+A and Ctrl+click act on the focused
  row's folder.
- Selecting in another folder first clears the old one.
- Collapsing a folder clears the selection inside it.
- The drag box (rubber band) is not started in Tree: it spans folders by nature.
