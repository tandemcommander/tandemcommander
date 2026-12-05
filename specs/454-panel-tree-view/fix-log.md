# 454 panel tree view - fix log

## Baseline (2026-12-05, HEAD after `[Spec Kit] Add tasks`)

- `python tools/check_encoding.py --strict` → `TOTAL: 0 finding(s)`
- `build.cmd` (Debug x64) → BUILD SUCCEEDED
- `saltests` → `saltests: 289081 checks, 0 failed`
- Alt+1 today: `CM_ACTIVEMODE_1` reaches `SelectViewTemplate(0)`. Both guards refuse it:
  `IsViewTemplateValid` (`fileswn2.cpp:1113`, "tree is not supported yet") and the
  `templateIndex == 0` return in `SelectViewTemplate` (`fileswn2.cpp:1128`). The panel does not
  change: the defect "Alt+1 does nothing" is reachable as described.

## Analyze pass (cross-artifact, run inline)

Every FR maps to a task:

| FRs | Tasks |
|---|---|
| FR-001 | T005 |
| FR-002 | T036 |
| FR-003 | T005/T030 |
| FR-004 | T018 |
| FR-005 | T012 |
| FR-006/007 | T014 |
| FR-008 | T014 |
| FR-009 | T005/T006 |
| FR-010 | T014 |
| FR-011 | T010/T035 |
| FR-012/013 | T015-T017 |
| FR-014-016 | T011 |
| FR-017 | unchanged keys |
| FR-018 | T031 |
| FR-019-021 | T028/T029 |
| FR-022 | T036 |
| FR-023 | T030 |
| FR-030-035 | T019-T024/T027 |
| FR-036 | T027 |
| FR-037 | T026 |
| FR-038 | T032/T033 |
| FR-040-042 | T034-T037 |
| FR-043 | T038-T041 |
| FR-044 | keys only, T016/T028 |

Success criteria:
- SC-003: probe R3/R4.
- SC-001/006: timing rows of the probe.

No CRITICAL or HIGH gaps were found.

## Work log

### 2026-12-05 - US1 core and the first probe run

- `src/common/saltreeview.h` + `TestTreeView454` (74 checks); `src/fileswnt.cpp` (new) holds the tree:
  state, row maps, prefix painting, reading of expanded folders, expand / collapse / recursive, keys,
  selection confinement, re-root, reveal, the remembered roots, the snooper's recursive watch.
- Row <-> item mapping at the list box boundary (`filesbx1.cpp` paint, rect, ensure-visible, visible,
  predict, `GetIndex`; `fileswna.cpp` `RefreshArr`; `fileswn2.cpp` `RefreshListBox` focus/top rows).
- Template 0 unlocked (`IsViewTemplateValid`, `SelectViewTemplate`, `GetNextTemplateIndex`, View menu,
  Views page columns, customize enablers, tab clamp 0-9 + saltests). D2: `TreeWanted`,
  `TreeSyncTemplate` at the start of `ReadDirectory`; `GetViewTemplateIndex` answers 0 while wanted.
- Persistence: "View Type" 2 + "Tree" 1, "Tree State" (Save history only), per tab (`CPanelTab::TreeState`),
  Clear History clears the remembered roots of every panel and tab.
- Plug-in contract C1: `SetViewMode(TREE)` refused, `GetViewMode` reports TREE only for a disk tree.
- Probe seam (Debug only): registered message `TandemCommander.TreeProbe454` + `TC_PROBE_TREE_DUMP`.
- Build traps met: a heredoc collapsed `'\'` to `'\'` (C2001) - fixed, CRLF restored on the files an
  earlier `sed -i` had converted; `BOOL` vs `bool` in a lambda (C3487).

Probe run 1 (`probe/tree454_probe.ps1`, hidden desktop): 11 PASS / 5 not PASS. Findings:
- the unreadable mark and the cycle mark were lost at the next listing (`TreeReadExpanded` cleared
  them; a refresh re-reads only expanded folders) - fixed: marks live until the user's next attempt or
  another root; cycles in their own set; KnownEmpty only while expanded;
- a Shift range had no anchor: each step used the row being left, so Shift+Down from the last file of
  a folder selected a row of the next folder - fixed: `TreeShiftPressed` at the first Shift press
  stores the anchor's folder (both Shift sites: panel and command line);
- R2/R6/R7 were also a probe bug (`-match` inside the row parser overwrote `$matches`).
Probe run 3: 16 PASS / 0; registry restored, identical hash.

### 2026-12-05 - quick search, length invariant, configuration page (US1 polish, US5)

- Quick search (FR-037) in a tree: matches the row's own name, keeps the folders above a match
  (`QFApply` tree branch), the focus chosen after install (`QFChooseFocusShown`); Right / Left during a
  search end it first (rule 244) and expand / collapse. Probe R17, R18.
- Length invariant: a relative name is always shorter than `SAL_LISTING_NAME_MAX_BYTES` (780). A folder
  whose children would not fit is refused whole (`ERROR_FILENAME_EXCED_RANGE`, everything already added
  rolled back) and gets the "too deep" note on the information line - so every fixed `SAL_FIND_NAME_U8`
  buffer fed from `Name` is safe and nothing is ever cut.
- The reason a folder cannot be listed is kept (`UnreadableWhy`) and shown on the information line;
  cycle and too-deep notes likewise (`TreeRowNoteText`).
- Configuration page *Tree View* (`CCfgPageTreeView`: indent, guides, remember expansion, limit,
  exclude masks, show excluded) + View menu toggle `CM_TREE_SHOWEXCLUDED`.

### 2026-12-05 - US2: commands act on the right folder (FR-030..FR-036)

Helpers (`fileswnt.cpp`): `TreeNameSkip`, `TreeItemFolder`, `TreeCommandFolder`, `TreeItemsFolder`
(an explicit item list; refuses with `IDS_TREE_MOREFOLDERS` when the items are not in one folder -
never guessed), `TreeTargetFolder` (FR-033), `TreeSetNextFocusName`, `TreeSetNextFocusInFolder`,
`PostChangeOnItemFolder`, `TreeExpandForNewItem`, `TreeNewItemSubject`.

- Rename dialog and quick rename: the field shows the own name; the rename is built in the item's
  folder (`RenameFileInternal`); the focus follows by relative path; the change notice goes to the
  item's folder.
- F7 / Shift+F4: the target is `TreeTargetFolder`; the dialog says "(in <folder>)"; a collapsed target
  folder opens and the new item gets the focus.
- F5 / F6 / F8 / change case / attributes / convert (`BuildScriptMain`): the source path is the items'
  folder, the names are own names; a relative target typed in the dialog is resolved next to the items
  (`ParsePath` gained `relBase`); `SalSplitWindowsPath` gets the own name and the items' folder; the
  target panel's default target is its `TreeTargetFolder`; the focus after a copy to a plain name follows
  in the tree. Occupied space of all folders (countSizeMode 2) reads each folder where it is.
- Recycle Bin delete: the items' folder is checked whole for trimmed components, own names are sent.
- Reveal (FR-021): `ChangePathToDisk` reveals a path below the root in place (`TreeReveal`) - no new
  listing, no history entry; outside the root the path changes (re-root) as before.
- Shell / clipboard / drag and drop / Enter association / Ctrl+Enter (fork 1, `shellsup.cpp`,
  `fileswn2.cpp`, `fileswn9.cpp`, `editwnd.cpp`): single-level PIDLs from the items' folder; paste and
  a drop on empty space or a file go to `TreeTargetFolder`, a drop on a folder row into that folder
  (FR-034); the shell paste route now also honours an explicit paste folder (an old defect the tree made
  visible); copy-name keeps the relative folder part; Ctrl+Shift+Enter puts the relative folder in front
  of the 8.3 name.
- Probe rows R19-R26 added (F7 on a file and on a collapsed folder, rename, F5 to a plain name, F5 / F6
  to the other panel, F8, F8 after an Insert in two folders).
