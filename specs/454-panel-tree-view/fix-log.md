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

### 2026-12-05 - re-root, archive return, packers, measurement runs 4-7

- **Probe run 4** (13 PASS then PROBE ERROR): after R13 the probe's `Do-ChangeDir $Root` only
  revealed `root` inside the new tree (the correct FR-021 effect), so the next rows ran in the wrong
  root. Found: FR-019 had no command - Ctrl+PgDn only. Added *Set as Tree Root*
  (`CM_ACTIVE/LEFT/RIGHT_TREESETROOT` 2955-2957, `IDS_TREE_SETROOT`) at the end of the list of views
  (View-mode menus of Left / Right and the Views button); grayed unless the panel is a tree with a
  folder row focused. `TreeSetRootAt` sets `Rerooting` around its `ChangePathToDisk`, so a folder below
  the root re-roots instead of being revealed. R13 now ends with the command (R13b), R13c checks that
  Change Directory below the root reveals.
- `AcceptChangeOnPathNotification`: a tree refreshes on a change anywhere below its root (the
  recursive watch reports the changed folder, not the root); the drive-root case `C:\` is handled.
- Archive / plug-in FS targets of F5 / F6 (`fileswn8.cpp`) and Alt+F5 / Alt+F9 (`fileswn7.cpp`):
  `CTreeCommandProjection` gives shallow copies named by own names and the items' folder; it rewrites
  `data->Indexes`, so callers project a copy (`std::vector<int>`). `ScanMoveSelectionForDirLinks`,
  `PackArchiveIsSelectedSource` and `SetWorkPath` take the projected folder.
- **Probe run 5**: 28 PASS. Rows R27-R29 added (pack a nested file, archive round trip, too deep).
- **Probe run 6**: R28 FAIL - after Enter on the archive and Backspace at its top, the panel came back
  in `root\src\lib` as a new root, not in `root` with `src\lib\util2.zip` focused. Cause: entering the
  archive reads it through `ReadDirectory`, whose `TreeBeforeRead` / `TreeSyncTemplate` replaced
  `CurrentRoot` with the archive's path before `TreeReturnRoot` could use it. Fix: `TreeSyncTemplate`
  keeps the tree's root in `LeftRoot` when the panel leaves the disk; `TreeReturnRoot` uses it and the
  disk clears it.
- **Probe run 7**: 31 PASS, 0 not PASS, registry restored identical (SHA-256 7ADAFD51...).
- Checkpoint commit `8b1e8db4`; review round 1 started on it (three refute-first reviewers: command
  data safety, tree core, configuration / persistence / compatibility).
- Found while writing the help: with *Browser-like tab shortcuts* (312) Ctrl+PgDn is Next Tab, but
  the new menu item showed `Ctrl+PgDn` and `IDS_TREE_TOODEEP` told the user to press it (severity 2).
  The menu item drops its key text in that mode (as the 312 menus do); the message names the command.
- Help: `environment_treeview.htm`, `configuration_treeview.htm` (contents, index, aliases
  `IDD_CFGPAGE_TREEVIEW`, `CM_*_TREESETROOT`), Alt+1 in `environment_selview.htm`. `PRIVACY.md`
  *Settings and history*: what the tree stores, under which switches, *Clear History*. CHANGELOG entry.
- Shell context menu *Paste* on a folder row (`shellsup.cpp`): the target was built with `strcpy`
  from `GetPath()` + the row's Name (in a tree a relative name up to 780 bytes) with no length check
  (severity 4, found by fork 1). Now `SalPathAppend` into the `SAL_MAX_PATH_UTF8` buffer; a path that
  does not fit is refused with `IDS_TOOLONGPATH`, the paste is not run.
- spec.md *Assumptions*: D2, D3, D10 recorded (T002).

### 2026-12-05 - review round 1, reviewer C (configuration, persistence, compatibility)

No blocking defect. Findings and what was done:

1. Menu mnemonics (severity 4): `&Tree` took Alt+L, T from `&Tabs`, `Set as Tree &Root` took
   Alt+L, R from `&Refresh` (the menu runs an item at once only for a unique letter). Free letters in
   Left / Right: A J K N P Q U V Z. `IDS_TREE_VIEW` is now `Tree` without a letter (Alt+1 is its key),
   `IDS_TREE_SETROOT` `Set &as Tree Root`.
2. A stale panel-level `Tree` = 1 (left by 0.4.0, which rewrites `View Type` but not `Tree`) turned a
   Brief view chosen in 0.4.0 back into Tree (severity 3). New pure rule `SalTreeStoredView` - `Tree` 1
   counts only with `View Type` 2 - used for the panel and for the tabs; 6 saltests checks.
3. *Clear History* could restore a remembered expansion through the rescue path change and save it
   again (severity 3): `OnClearHistory` clears both panels' tree memory before the rescue change too.
4. PRIVACY.md, 6. help mapping: done in this session (see above). 5. translations: T039, still open.
7. `EM_LIMITTEXT` of the two number fields was overridden by `ti.EditLine` (severity 1): sent after it.
8. Labels likely cut in translations (severity 2): the page is laid out with each label on its own
   full-width line and its field below; the masks label is two lines high.
- Note: the `SetViewMode(VIEW_MODE_TREE)` comment said a disk tree; it runs only for panels with
  plug-in data - comment corrected.

Build: BUILD SUCCEEDED, saltests 289163 checks, 0 failed.

### 2026-12-05 - review round 1, reviewer A (command data safety)

No command acts on a same-named item in another folder through the main routes; no overflow, no cut
path. Findings and what was done:

1. 8.3 fallback looked in the root (severity 5): View / Edit replaced the whole relative name with the
   DOS name (`root\LONGNA~1.TXT` instead of `root\src\LONGNA~1.TXT`); another file of the root with that
   8.3 name could be opened, edited or run. View / Edit keep the folder part (`dosSkip`); Execute (Enter)
   skips the fallback for a tree row (the long name then opens in its own folder; names are WTF-8, the
   fallback is a legacy of code-page names).
2. Copy / Move / Convert filter masks matched the relative name (severity 4: `temp*` missed
   `src\temp1.txt`, the excluded file was moved). `BuildScriptMain` matches the own name
   (`TreeDisplayData`).
3. A drop on a plain file row went to the focused folder (severity 4). It now goes into the file's
   folder (`treeFileRow` in `GetCurrentDir`); help updated.
4. Plug-in commands worked on the focused root item while the selection lay in a nested folder
   (severity 3). `GetPanelSelection` returns FALSE then (nothing to work with for the plug-in).
5. `CallPluginOperationFromDisk` was not projected (severity 2): now `CTreeCommandProjection`.
- Minor: the shell menu on items of more folders said "path too long" - now `IDS_TREE_MOREFOLDERS`;
  dead helpers `TreeCommandAtRoot`, `TreeScopeFolder` removed. Not changed: the F5 / F6 default target
  falls back to the other tree's root when its focused folder does not fit (severity 1, the dialog shows
  it); going to a folder below the root by path focuses that folder (FR-021 by design), so Select All
  then selects in the folder above it (F8 still asks).

Build: BUILD SUCCEEDED, saltests 289163 / 0 failed, encoding TOTAL: 0.

### 2026-12-05 - review round 1, reviewer B (tree core)

No crash, no data loss. Findings and what was done:

1. The icon reader could read freed names after a collapse (severity 5): the visible-items arrays
   still pointed to names `TreeRemoveUnder` freed, and the reader was woken before they were
   invalidated. `TreeRemoveUnder` invalidates both arrays first (as `ReadDirectory` does).
2. Recursive expansion scanned all folders per queued folder - O(folders x dirs) (severity 4). The
   children read now are the tail of `Dirs` (sorted only after the loop); the ones listed before come
   from a parent -> children map built once.
3. Refresh storms from the recursive watch (severity 4): after a refresh of a tree that watches its
   subtree the snooper pauses `REFRESH_PAUSE_TREE` (1000 ms) instead of 200 ms - a busy subtree
   refreshes the tree at most about once a second. The first change still shows at once (R14 0.5 s);
   the pause is the snooper's one, so the other panel's next refresh may wait up to 1 s too.
4. Quick search Home / End / PgUp / PgDn used item order (severity 3): Home / End start at the first /
   last row, the page is counted in rows. Probe R30 (End = `README.md`, Home = `src\app\README.md`).
5. `SetCaretIndex` compared items with rows in its no-flicker scroll test (severity 2): rows.
6. Expanding an empty folder did not start the recursive watch (severity 3): `SnoopTreeWatch` on any
   successful expansion.
7. A vanished focused row handed the focus to an item of another folder (severity 3): the refresh
   focuses the nearest folder above it that is still listed.
8. The remembered focus was stored but never read (severity 3, FR-022): `TreeRestoreState` keeps it,
   `CommonRefresh` focuses it when the caller asks for no other row. Probe R31 then still FAILED (focus
   `..`): measured with a temporary trace - `TreeBeforeRead` saw `FocusedIndex` 10 but no item, because
   `ChangePathToDisk` sets the old listing aside before `ReadDirectory`; the stored focus was always
   empty. `ChangePathToDisk` now calls `TreeCaptureState` before it leaves a tree's root (the listing
   is still there). R31 PASS (negative control: FAIL in runs 9-13).
9. A stale Esc could drop the expansion on a refresh (severity 3): only an Esc held now counts (0x8000).
10. A stale "known empty" mark could hide a chevron (severity 2-3): cleared at the start of every
    re-read of the expanded folders and with collapse-all.
11. `TreeReveal` had a byte-length guard before a case-insensitive compare (rule 092, severity 2):
    removed; the next separator is taken after the listing's spelling.
12. Overlay priority compared item indexes with a row range (severity 2): in a tree the visible-items
    array keeps the sorted item indexes of its rows (`ArrItems`), `ArrContainsIndex` searches them.
13. Selecting items one by one was O(N) each (severity 2): `TreeConfineSelection` skips the scan when
    the item selected last is still selected in the same folder (the selection is in one folder).
14. `QFApply`'s tree branch did not check the map allocation (severity 1-2): it runs only with `ok`.
15. Not changed: an expand / collapse re-measures all rows through `RefreshListBox` - the same cost as a
    refresh of a classic listing of that size.

Probe run 15: 33 PASS, 0 not PASS, registry identical. Build OK, saltests 289163 / 0, encoding 0.

### 2026-12-05 - Translations (stop-rules 2.13)

- Step 0 (`git diff $(git merge-base main HEAD) -- src/lang/*.rc* src/texts.rh2 src/lang/lang.rh`):
  new dialog `IDD_CFGPAGE_TREEVIEW` (6306: caption + 7 texts); new strings IDS_TREE_LIMITREACHED,
  BADINDENT, BADLIMIT, TOODEEP, UNREADABLE, CYCLE, SHOWEXCLUDED, CREATEDIR_IN, NEWFILE_IN,
  MOREFOLDERS, SETROOT; changed IDS_TREE_VIEW_NAME (13675) and IDS_TREE_VIEW (13686) "Reserved" ->
  "Tree" (`english_fallback` set in the 8 `salamand.origin` files: STRINGTABLE:131:13675,
  STRINGTABLE:132:13686).
- Commands: `.\build.cmd`; `src\vcxproj\build_langs.cmd --export-templates --module salamand`;
  `python -m translate.merge --module salamand --templates <tpl> --formality prefer_more --dry-run`
  (20 gaps per language, ~862 characters); the real merge with `--budget 15792` (6,968 characters
  sent, 0 validation failures); two more merges after the pins (nothing sent);
  `python -m translate.slt --verify` (306 files, round trip byte-exact); `.\build.cmd full` BUILD
  SUCCEEDED (22 modules x 8 languages).
- Read back in all 8 languages. Pinned in `translations/ui-overrides.json` (`_feature_454`):
  - IDS_TREE_VIEW / IDS_TREE_VIEW_NAME: DeepL gave case forms (cs "stromu", sk "strome", hu "fában",
    lower-case fr/nl/ro/es): pinned as the menu / mode-list names (cs/sk "Strom" / "Stromový",
    de "Baum", fr "Arborescence", nl "Boomstructuur", hu "Fa", ro "Arbore", es "Árbol").
  - de: "Baumstamm" (tree trunk) for the root and "Erweiterte" (advanced) for expanded were wrong;
    SetRoot, TooDeep (quotes the menu command), Remember, Limit, LimitReached, Cycle, ShowExcluded,
    NewFileIn; Ctrl+PgDn as the corpus spells it (Strg+Bild ab).
  - nl: "boomstam" -> "hoofdmap van boom", the TooDeep message quotes the same command; ShowExcluded
    word order; LimitReached "Configuratie > ...".
  - fr: the example masks got spaces around ';' (not the literal masks) - restored; NewFileIn had
    « » quotes; LimitReached named the page differently from its caption.
  - es: NewFileIn had « » quotes; LimitReached page name as the caption; Cycle "de ella" -> "de él".
  - hu: "nem van kibontva" -> "nincs kibontva"; "%s-ben" after a path -> "itt: %s"; "a fán" ->
    "a fában"; tabs are "lap" (the Tabs page), not "fül".
  - cs/sk: tabs are "karta" (the Tabs page), not "záložka"; the Remember label shortened.
  - ro: TooDeep quoted a command that is not the menu's; "dosar" -> "folder" as in the dialog.
- Accelerators: the dialog's six mnemonics are unique in every language. Set as Tree Root and Show
  Excluded Items are inserted at run time into the Left / Right menu, which the merge's duplicate
  check does not see: a script over the menu's items (Change Drive, Go, the view names, Sort by,
  Show, Customize View, Zoom, Swap, Filter, Refresh, Tabs) found a clash in all 8 languages (e.g. cs
  "N&astavit" vs "&Aktualizovat", de "&Stammordner" vs "&Symbole", es "e&xcluidos" vs "Ma&ximizar").
  Pinned free letters; a first choice (cs/sk "vy&loučené", de "&Elemente") clashed with
  "Descriptions" in string bundle 132 (the merge's count rose 148 -> 151) and was moved. Final: 148,
  as before the feature (all pre-existing), and no clash in the menu in any language.
- Layout drift: 0 in every language (each `salamand.slt` changed by exactly the feature's 25 new and
  2 changed lines).

### 2026-12-05 - review round 2 (two independent reviewers on af51b0fd)

Reviewer V verified the round-1 fixes (classic views unchanged on every changed path; thread safety
of `ArrItems`, ownership in `CallPluginOperationFromDisk`, the selection hint, the capture in
`ChangePathToDisk`, the restored focus, quick-search keys, 8.3 fallback, drop target - correct).
Reviewer W read the areas round 1 covered least (tabs, keyboard/mouse selection, painting, sorting,
other-panel interactions, live configuration). Both found the tab-switch defect independently.

1. A tab switch revealed the target tab's location in the rows of the tab left (severity 5; W1, V-F1):
   `TreeLoadMemory` cleared `CurrentRoot` but the old rows stayed, `ChangePathToDisk` revealed in them
   - a folder expanded twice (every child listed twice), the tab lost its root, the old selection
   stayed; an archive's `LeftRoot` of another tab re-rooted the target. `TreeReveal` refuses while
   `CurrentRoot` is empty (the listing on screen is not the loaded state); `TreeLoadMemory` clears
   `LeftRoot`. Probe R32 (negative control: FAIL - B stayed at A's root, 4 rows twice).
2. Smart Mode narrowed the Name column of the Tree template - deep rows cut with "..." and no
   horizontal scroll (severity 3, FR-010; W2): never in a tree. Probe R35 (seam: `nameW`, `boxW`,
   `narrowed`; negative control: narrowed=1, nameW=boxW).
3. Tabs kept and saved remembered roots after *Remember expanded folders* was turned off (severity 4,
   PRIVACY.md; W3): saving goes through `SalTreeStoresState(saveHistory, remember)` (saltreeview.h,
   4 saltests checks) for panels and tabs; turning the option off clears the remembered roots of both
   panels and all tabs (`TreeClearHistory`). The toggle itself is a person check (the configuration
   dialog is not driven by the probe).
4. Duplicate Tab and Move Tab to Other Panel dropped the tab's tree state (severity 3; W4): copied.
   Probe R33 (negative control: the copy collapsed).
5. Alt+Right only revealed a deeper root while the history moved on (severity 3; W5): Back / Forward of
   the panel's own history re-root (`CTreeRerootScope` in `CPathHistory::Execute`); the directory
   history (Alt+F12) still reveals (spec Assumptions). Probe R34 (negative control: forward stayed at
   the root).
6. Quick search with Shift selected across folders, wiping the selection (severity 2; W6):
   `QSSetSel` selects only in the Shift range's folder (`TreeInShiftFolder`). NOT DRIVEN (Shift is
   read with GetKeyState; no real keyboard on the hidden desktop) - a person check.
7. Rows hidden by the quick-search filter kept a selection in another folder (severity 3; V-F2):
   `TreeConfineToFolder` also clears hidden rows of the full listing outside the folder, and the
   confinement runs while a filter shows no selected row. NOT DRIVEN (Shift) - a person check.
8. A vanished focused root item handed the focus into an expanded folder (severity 2; V-F3): the
   fallback considers only root items; the parent is compared by the file system's rule (rule 092).
   Probe R37 (negative control: focus `docs\guide.txt`).
9. A refused paste fell through to run shell command 0 (severity 1, unreachable; V-F4): a
   `pasteRefused` flag skips the execution.
10. `ArrContainsIndex` fell back to a row range for a tree whose item array could not be allocated
    (severity 1; V-F5): `ArrTree` says "no" then.
11. A reveal that failed half way stored its expansions into the old root's memory (severity 1; V-F6):
    `CTreeChangeCapture` captures before the reveal and keeps `TreeBeforeRead` from overwriting it.
12. Not changed: `LeftRoot` is per panel (cleared on a tab switch now); with Remember off a tab switch
    opens the root collapsed (documented in help and spec).

Measured on the way: a probe-only artefact, not a product defect. A Refresh command the probe sends
(SendMessage from another process) while the snooper's refresh reads the folder is delivered inside
`ReadDirectory` (its `PeekMessage` calls deliver sent messages), and `CM_*REFRESH` ends the
stop-refresh mode on purpose ("safety catch"), so the nested `ReadDirectory` fills the listing the
outer one still writes to - every row twice, also in Detailed (traced: RF/RD start, nested RF/RD, end
counts 6/12). The same code is on main; a key press is posted and is never delivered there. R35 no
longer sends Refresh after creating files (it waits for the automatic refresh).

Probe runs 16-25: 38 PASS, 0 not PASS (run 25), registry identical every time. Build OK, saltests
289167 / 0, encoding 0.

### 2026-12-05 - review round 3 (two independent reviewers on f543628f)

Reviewer X refuted the round-2 fixes; reviewer Y read persistence, configuration, help, PRIVACY,
the subtree watch and the exclusion masks. Nothing loses data; all severities 1-3 (one 4).

1. Smart Mode still narrowed the tree's Name column on every resize (severity 3, X-F1):
   `CFilesBox::LayoutChilds` repeats the Smart Mode pass on WM_SIZE - never in a tree now; the
   header menu greys *Smart Mode* in a tree and the command does nothing there
   (`GetSmartColumnMode` FALSE). Probe R39 (window 700x500, then 1500x900; negative control:
   narrowed=1, nameW=boxW).
2. Back two entries from an archive to a root below the tree it was entered from landed on the old
   root (severity 3, X-F2): `TreeReturnRoot` yields while Back / Forward re-root. Probe R38 (seam
   wParam 5 = the Back list's entry; negative control: back at `root`).
3. A tab switch that stayed on the original path without reading it (a plug-in FS that could not be
   opened) left the old rows with the state cleared (severity 4, X-F3): `SwitchToTab` posts a refresh
   when `TreeListingUnread()`. Not driven (needs a plug-in FS that refuses; a person check).
4. *Remember expanded folders* off still filled the memory, which came back when the option was
   turned on again (severity 2, X-F4 = Y-F4): `TreeCaptureState` / `TreeBeforeRead` keep nothing
   with the option off, `TreeGoUp`'s one-step state is dropped after its step, and
   `TreeClearHistory` also clears closed tabs (Reopen Closed Tab). Probe R42 (negative control:
   memory=3).
5. A focused file that vanished with its folder handed the focus to the old caret position, a row of
   another folder (severity 1, X-F5): the last root item of its kind. Probe R44 (negative control:
   focus `src\build.cmd`).
6. The exclusion masks were not applied when the view changed (severity 3, Y-F1): Alt+1 on a root
   with nothing remembered kept the excluded names until a refresh, and Detailed lacked them after
   the tree. `TreeEnter` reads the folder when `TreeMasksHide()`, and leaving the tree on a disk
   does too. Probe R40 (masks `zz_hidden`; negative control: the tree showed `zz_hidden`).
7. A busy subtree kept the tree reading itself (severity 3, Y-F2): the snooper's pause after a tree
   refresh is `SalTreeRefreshPause` - twice the refresh's own duration, at least 1 s, at most 10 s
   (saltreeview.h, 7 saltests checks). Not changed: the same-path workaround (`sameHandle`) for a
   classic panel of the same path - it is there for a Windows quirk of UNC handles, and the pause
   bounds its cost; an Esc held during a long refresh stops it as the classic read does.
8. A refused subtree watch lost the automatic refresh for good (severity 3, Y-F3):
   `SnoopFindFirstChange` keeps the flat watch. Debug fault injection
   `TC_PROBE_REFUSE_SUBTREE_WATCH` (contract). Probe R41 (negative control: the new file never
   appeared in 9 s).
9. An archive entered from an expanded tree kept a recursive watch (severity 2, Y-F5): the archive
   branch of `ReadDirectory` calls `SnoopTreeWatch`. Probe R38 `snoopRec` (negative control: 1).
10. A USB disk reported as fixed lost its safe-removal registration after an expand (severity 2,
    Y-F6): `SnoopTreeWatch` registers the device as `AddDirectory` does (REMOVABLE or FIXED). Not
    driven (needs such a disk; a person check).
11. An over-long "Tree State" showed "Error Loading Configuration" at the start (severity 2, Y-F7):
    the size is read first, a value that does not fit is ignored (panel and tabs). Probe R43
    (40,000 characters; negative control: the box blocked the start).
12. The Altap / Open Salamander import replaced the Tree view's columns with the old program's
    never-used template 0 (severity 2, Y-F8): the import starts at template 1. Not driven (the
    import runs through its dialog with an old configuration; a person check).
13. A root holding a separator character would split its record (severity 1, Y-F9): `Serialize`
    skips it (saltests).
14. Help: the masks only hide rows - F5, F6, F8 and the size of a folder include its hidden items
    (Y-F10). Noted only: the configuration page index after a 0.4.0 round trip (Y-F11, as 312).
15. Noted only (X): `ShiftFolderSet` stays set after a Shift pressed in another window (severity 1;
    the next Shift press resets it).

Probe runs 26-28 (run 26 stopped: a variable named `$started` replaced `$Started`, the list of the
probe's processes - PowerShell names are case-insensitive - and `finally` threw before the registry
was restored; the instance was stopped and the registry restored from the backup by hand, identical
hash; `finally` now cannot throw before the restore). Run 28: 45 PASS, 0 not PASS, registry
identical. Build OK, saltests 289176 / 0, encoding 0, `build.cmd full` BUILD SUCCEEDED.

## Review round 4 (two fresh refute-first reviewers: A the watch and refresh, B file operations)

1. The scaled pause of round 3 (item 7) was global (severity 4, A-F1): the snooper's pause stops
   every panel's watch, so a slow tree delayed the other panel's own changes by up to 10 s. The
   snooper is back to the classic 200 ms for everyone; the tree panel delays its own refreshes:
   a change the snooper reports for a panel with a subtree watch waits, on `IDT_TREEREFRESH`,
   until `SalTreeRefreshPause` after its last refresh is over (twice that refresh's duration,
   1-10 s), changes meanwhile join the waiting one; the timer is killed when a new listing comes
   (`InvalidateChangesInPanelWeHaveNewListing`). Probe R45 (two changes in an expanded folder:
   both appear). Its negative control (the timer never posts) PASSED: on the hidden desktop the
   window is never active, and an inactive panel already delays every change by its own 2 s
   timer before this one applies - the tree's timer is NOT DRIVEN here; a person check (a busy
   folder in an active window, the other panel still refreshing at once).
2. The duration was measured from the snooper's post to the event, which a leftover signal could
   end at once (severity 2, A-F2): it is measured in the panel around `RefreshDirectory`.
3. A failed subtree watch was retried flat after any error (severity 2, A-F3): a share that is
   gone blocked twice. The flat retry only for `ERROR_INVALID_FUNCTION`, `ERROR_NOT_SUPPORTED`,
   `ERROR_INVALID_PARAMETER` (the Debug refusal of R41 reports `ERROR_NOT_SUPPORTED`; R41 PASS).
4. `MyTimeCounter++` outside `TimeCounterSection` in `SwitchToTab` (severity 1, A-F4): both sites
   enter the section.
5. Find's *Focus* (and `FocusNameInPanel`, the viewer, plug-ins: `WM_USER_FOCUSFILE`) on a file
   below a tree's root focused a same-named file at the root, or the folder row (severity 6 by the
   reviewer, B-1; fixed here - it is the feature's own defect and small): in a tree the folder is
   revealed with the name (`ChangeDir(path, -1, name)` - its folder expands) and the focus name is
   the root-relative one (`TreeSetNextFocusInFolder`). A file that is gone since: the tree keeps
   its root and focuses the folder (`TreeReveal` falls back to the folder row) - before, it
   re-rooted there. Seam wParam 6 (contract). Probe R46 (negative controls: the root's
   `README.md` was focused; a gone file re-rooted at `f46`).
6. The Recycle Bin decision classified the root's drive, not the items' folder (severity 4, B-2):
   a link or a mounted volume below the root (a share, a USB disk) counted as fixed, and mode 2
   sent the files to a bin that is not there - deleted for good without a word. `FilesAction`
   classifies `srcFolder` (and traces it); the copy dialog's ADS and permission options too
   (B minor). Not driven (needs a link to a share or a removable volume; a person check).
7. Plug-in menu states counted nested tree rows a plug-in is never shown (severity 4, B-3):
   Checksum's *Verify* was enabled on `src\x.md5` and read a NULL item. Nested rows set no
   focus or selection state (`plugins2.cpp`); `GetPanelFocusedItem` sets `*isDir = FALSE` when it
   returns NULL for one. Not driven (plug-in menu commands are not reachable from the seam; a
   person check).
8. `BuildScriptMain` classified the root's medium for the read-only clearing, the current folder
   and the Novell fast move (B minor, severity 1): the items' folder (`sourcePath`, computed first).

Probe runs 29-32: run 30 R46 FAILED - the probe set `TC_PROBE_FOCUS_FILE` after the program had
started (set before the start now); run 31 R46, R35, R39 FAILED - an earlier row had deleted
`docs\README.md`, the Focus re-rooted at `docs` and the rows after it ran there (finding 5's second
half; R46 uses its own folder `f46`). Run 32: 47 PASS, 0 not PASS, registry identical. Build OK,
saltests 289176 / 0, encoding 0, `build.cmd full` BUILD SUCCEEDED.

## Review round 5 (two fresh refute-first reviewers: A refuting round 4 plus memory safety, B the interaction)

A (nothing loses data or a reported change; findings 1-3 severity):
1. The tree's delayed refresh bypassed the inactive-window throttle (severity 3, A-1): its timer
   posted an active refresh, so an inactive tree refreshed every 1 s with all icons. The tree
   branch is skipped for an inactive refresh, and the timer posts `WM_USER_INACTREFRESH_DIR`
   while the main window is not in the foreground.
2. `*failReason` unset when a path change was a reveal (severity 2-3, A-2): set to
   `CHPPFR_SUCCESS` (plug-ins' `ChangePanelPath`, `ChangeDir` read it).
3. The flat fallback was an allow-list of three errors (severity 2, A-3): a redirector refusing
   with another code lost the automatic refresh. Now a deny-list: no retry only when the folder or
   the share is gone or denied (path/file not found, bad net path/name, net name deleted,
   unexpected net error, semaphore timeout, access denied). R41 PASS.
4. The viewer's next/previous file could use a listing up to 10 s old (severity 2, A-4):
   `WM_USER_ENUMFILENAMES` runs a waiting tree refresh at once, as the inactive one.
5. The pause after a re-root came from the old root's refresh (severity 2, A-5): a new listing
   (`InvalidateChangesInPanelWeHaveNewListing`) clears the measurement; a refresh sets it after.
6. Noted only (severity 1, A-6): a message box during a tree refresh counts as its duration - the
   next change waits at most 10 s, once.
7. An empty name in `WM_USER_FOCUSFILE` (the cache's temporary folder, `mainwnd3.cpp`) in a tree
   passed "" as the focus and stored `rel\` as the next focus (severity 1, A-7): "" = the folder
   only.
8. Plug-in states with the selection in a nested folder and the caret on a root row (severity 2,
   A-8): `GetPanelSelection` gives nothing there - the focused states are cleared too.
9. `BuildScriptMain`'s rewritten medium lines called A APIs with UTF-8 paths (severity 1, A-9):
   `SalSetCurrentDirectoryU8`, `MyGetVolumeInformation`.

B:
10. Space moved the focus to the next item of the listing, not the next row (severity 5, B-1): the
    next Space selected in another folder and the confinement cleared the selection just made.
    Space steps by rows as Insert. Probe R47 (negative control: the focus went to `src\lib`).
11. Unselect (by mask, all, by the focused name or extension) worked only in the focused row's
    folder (severity 4, B-2): F8 then acted on items the user had unselected. Unselecting scans
    every item; selecting stays confined. Probe R48 (negative control: `src\app\main.cpp` stayed
    selected).
12. Ctrl+Home / Ctrl+End / Ctrl+Shift+Up/Down used item order (severity 3, B-3): handled by rows in
    `TreeOnKeyDown` (Ctrl+Home the first file of the root, row 0 without one). Alt+Home/End/Up/Down
    stay classic: the selection is in one folder and its items keep their row order. Probe R49
    (negative control: the focus stayed).
13. A right-button drag selection re-anchored at the moving caret (severity 3, B-4): the drag
    keeps the folder it started in (`TreeShiftPressed` at its start, `TreeDragSelectRange`). Not
    driven (a mouse drag; a person check).
14. A fixed-width Name column let deep rows paint over the next columns (severity 3, B-5): the
    Name column of a tree is always elastic (`CopyColumnsTemplateToColumns`; the template keeps the
    user's choice), its *Elastic* header item greyed. Not driven (a person check).
15. A double click on an expander toggled twice (Alt: a recursive expand and then Properties)
    (severity 2-3, B-6): the second click does nothing on an expander. Not driven (a person check).
16. The recursive expand's wait window named the root (severity 1, B-7): the folder being expanded.

Probe run 33: 50 PASS, 0 not PASS, registry identical. Negative controls R47, R48, R49 failed as
expected (one build with the three fixes reverted). Build OK (the unused `root` removed),
saltests 289176 / 0, encoding 0.

## Review round 6 (two fresh refute-first reviewers: A refuting round 5, B the integration and the public texts)

A (nothing above severity 3, classic panels unaffected):
1. The double click guard tested the row under the cursor (severity 2, A-1): an empty folder loses
   its expander at the first click (`KnownEmpty`), so Alt+double click still opened Properties. The
   press that toggled a folder sets `TreeExpanderClicked`; its double click is swallowed whatever is
   under the cursor. Not driven (a mouse double click; the person check of round 5).
2. Ctrl+Shift+PgUp/PgDn (tabs off: Shift+PgUp/PgDn) paged in item order (severity 2, A-2): by rows.
3. The flat fallback's deny-list missed codes of a share or device that is gone (severity 2, A-3):
   network unreachable, host unreachable, network access denied, bad net response, not connected,
   no network, logon failure, connection aborted, device does not exist, not ready, invalid drive.
4. Ctrl+Shift+Home ran to the first root file, out of the folder, and Ctrl+Shift at an edge selected
   the focused row (severity 1-2, A-4): with Shift, Ctrl+Home goes to the first file of the focused
   row's folder; Ctrl never selects at an edge. Probe R49 extended (Ctrl+Shift+Home in `src\app`).
5. A column resize wrote the elastic Name width of a tree into the template (severity 1, A-5):
   skipped in a tree.
6. A right-button drag left `ShiftFolderSet` set for a later Shift range (severity 1, A-6): cleared
   when the drag ends (`TreeForgetShiftFolder`).
7. Noted only: Ctrl+R and other refreshes outside the handler clear the pause measurement (one
   change without a pause, severity 1); the viewer waits while a tree refresh runs for its next file
   (no deadlock found, severity 1-2).

B (nothing loses data, at most severity 4):
8. Copy / Move from a plug-in file system (FTP, SFTP, WebDAV) into a tree offered its root
   (severity 4, B-1, FR-033): `PluginFSFilesAction` takes `TreeTargetFolder` (the root only when
   the folder does not fit the plug-in's 2 x MAX_PATH buffer). Not driven (needs a plug-in FS; a
   person check).
9. `..` / Backspace / Ctrl+PgUp at the root of a share did nothing (severity 3, B-2): `TreeGoUp`
   returns FALSE when the root cannot be shortened and the classic `..` runs (the Network plug-in or
   the server's shares, 284). Not driven (needs a share; a person check).
10. A direct path change to a missing folder below the root re-rooted at its nearest existing
    folder (severity 3, B-3, FR-021): `TreeRevealMissing` - the error is shown as the classic
    shortened path's, the root stays, the nearest existing folder below it is revealed. Measured
    first: Change Directory and Find's Focus check the path themselves (`ChangeDir`: reported, the
    panel stays) - the routes are the directory history (Alt+F12) and a plug-in's
    `ChangePanelPathToDisk`. Seam wParam 7 (contract). Probe R50 (negative control: the root became
    `src`).
11. A refused subtree watch also lost the refresh after the program's own operations below the root
    (severity 2-3, B-4): `SnoopSubtreeRefused` (set by the snooper's fallback); a tree with it takes
    `AcceptChangeOnPathNotification` for paths below its root. Not driven (an operation from the
    other panel into a nested folder with the refusal; a person check).
12. Help: "the history" -> "the directory history (Alt+F12)" (Back / Forward re-root by design), and
    the missing folder's behaviour (B-5).
13. `IDS_TREE_UNREADABLE` said "cannot be displayed" in cs, sk, fr, nl, hu, ro, es - the row is
    shown, its content cannot be read (severity 1, B-6): pinned in `ui-overrides.json`; the merge
    (no characters sent), `slt --verify` byte-exact (306 files).

Probe run 35: 51 PASS, 0 not PASS, registry identical. Negative control R50 failed as expected.
Build OK, saltests 289176 / 0, encoding 0.

## Review round 7 (two fresh refute-first reviewers: A refuting round 6, B the robustness of the tree core)

A (nothing loses data; classic panels unaffected - every branch needs `IsTreeActive()`):
1. A missing folder below the root reported success (severity 3, A-1): `ChangePathToDisk` returned
   TRUE / `CHPPFR_SUCCESS` - the plug-in contract of `ChangePanelPathToDisk` (TRUE only for the
   path asked for) and the rescue path's configuration hint were broken. Now FALSE /
   `CHPPFR_SHORTERPATH` as a classic shortened path. Probe R50 (it ignores the return; the panel
   state is unchanged).
2. The refused-watch fix dropped the program's own "root with subfolders" notices (severity 3,
   A-2): Delete to the Recycle Bin, a plug-in's refresh request, the source of a move into an
   archive. A tree with a refused subtree watch skips only the exact root without subfolders.
   Probe R41 extended (seam wParam 8: the notice; the nested file is not seen before it, seen after;
   negative control: the prefix match skipped as before - the nested file never came).
3. A deleted root, and the stale row of the missing folder (severity 2, A-3): `TreeRevealMissing`
   returns FALSE when the root itself is gone (the classic change finds an existing folder) and
   posts a refresh when the first missing folder is still shown.
4. A folder that exists but cannot be listed re-rooted below the root (severity 2, A-4): the
   unlistable folder (or an access-denied path) is handled as a missing one - the nearest folder
   the tree can reveal gets the focus (walking up while a reveal fails), the root stays.
5. A false `TRACE_E` on every column resize in a tree (severity 1, A-5): its own branch.
6. Help: Change Directory and hot paths only report a missing folder (their own check); the
   directory history shows the nearest existing folder (severity 1, A-6).
7. `SnoopSubtreeRefused`'s comment named the snooper thread; it is written on the main thread with
   the snooper held (severity 1, A-7).
8. Ctrl+Shift+End ran to the tree's last row (severity 1, A-8): to the last item of the focused
   row's folder (as Ctrl+Shift+Home to its first file).

B (no crash; wrong or lost state and freezes):
9. A listing that broke off (a share dropped) showed the part as the whole folder (severity 3,
   B-1): `TreeReadFolderItems` checks the error after the last `FindNextFile` (as `ReadDirectory`);
   the folder is marked unreadable and nothing of it is shown. Not driven (a share that drops).
10. Twins of a case-sensitive folder (D and d) shared one state (severity 3, B-2): the tree's sets
    are keyed by the exact spelling (`TreeKey`); a remembered spelling in another case is found by
    the file system's rule only when it folds to one listed folder (`TreeFoldKey`). Probe R52
    (`fsutil file setCaseSensitiveInfo`; negative control: the folded key - d's items never came).
    The probe's own `Dups` grouped case-insensitively (PowerShell `Group-Object`): `-CaseSensitive`.
11. A tab switch cut the in-session expansion to the registry's 32 KiB (severity 3, B-3): a tab
    keeps `Serialize` without a cap; only the stored value gets it (`SalTreeStateForRegistry`, also
    for the inactive tabs' values). Probe R51 (900 expanded folders, about 37 KB; negative control:
    778 of 900 after the switch back); saltests: the uncapped value parses back whole, the stored
    one fits and keeps the shallow entries.
12. An expand, a recursive expand inside one huge folder, and the expanded folders of a refresh
    could freeze without feedback or a way to stop (severity 3, B-4): `CTreeReadWait` - the wait
    window after a second (none inside a caller's own: `SafeWaitWindowOwnedByThisThread`), Esc
    checked every 128 entries inside a folder; a stopped folder is not shown and not marked
    unreadable. Not driven (no Esc on the hidden desktop; a person check).
13. Esc during a refresh dropped the expansion for good (severity 2, B-6): an Esc counts only from
    the start of the read whose wait window says Esc stops it (no longer an Esc held for another
    purpose); the user's own stop leaves the rest collapsed.
14. Collapse-all and leaving the tree removed the rows once per top-level folder (severity 2-3,
    B-5): one pass (`TreeRemoveUnder` with an empty folder). Probe R51 (Alt+Shift+Left after it).
15. `TreeAddIcons` pumped sent messages while the arrays were half-built (severity 1-2, B-7): the
    `PeekMessage` loop removed (`WakeupIconCacheThread` purges the same message afterwards).
16. `TreeGoUp` changed the global Remember setting across a path change (severity 1, B-9): a
    per-panel `RememberForced`.
17. `Serialize` measured the depth in every comparison (severity 1, B-11): once per entry.
18. `UnreadableWhy` grew across roots; the row note was cut by bytes (severity 1, B-12): erased with
    `Unreadable`; `SalU8TrimIncompleteTail`.
19. B's unverified note, measured: OneDrive folders are reparse points (attributes 0x80410 here), so
    the tree treated them as links - a recursive expand stopped at each, their expansion was never
    remembered. `TreeIsLinkFolder`: a link is a reparse tag that names another place
    (`IsReparseTagNameSurrogate`: junction, symbolic link, mount point); read once per folder. The
    junction of the fixture stays a link (R10). Not driven (no cloud provider on the hidden desktop;
    a person check).
20. Noted only: collapsed rows' icon-cache entries are still read once by the icon reader until the
    next listing (B-8: bounded, the reader walks the whole cache as for a classic listing); work
    the user does before a deferred first refresh of a tree (B-10, severity 1).

Probe run 36: 53 PASS, 0 not PASS, registry identical. Negative controls R41 (notice), R51 and R52 failed as expected. `build.cmd full` OK, saltests 289182 / 0, encoding 0, clang-format on the changed lines.

## Review round 8 (two fresh refute-first reviewers: A refuting round 7, B conformance to the spec)

A (nothing loses data or crashes; classic panels unaffected):
1. Esc during a reveal re-rooted the tree inside the folder just stopped (severity 3, A-1): the
   classic change then listed the target. `TreeReveal` reports the stop (`TreeRevealStopped`):
   `ChangePathToDisk` changes nothing else (the folder reached has the focus, `CHPPFR_SHORTERPATH`),
   and the loop of `TreeRevealMissing` ends at a stop (no box, no refresh). Probe R53 (a debug seam
   9 stops a read as Esc does; negative control: the root became `slow53\deep53`).
2. A quick Esc tap while a refresh started by itself dropped the expansion (severity 2-3, A-2):
   an Esc counts only once the read's own wait window is shown (`TREE_READ_WAIT_DELAY`); the Esc
   that stopped a refresh is dropped from the queue by a message posted to the panel
   (`WM_USER_TREE_DROPKEYS` - posted messages come before input; no `PeekMessage` while the arrays
   are half-built). Not driven (the timing of a real Esc; a person check).
3. Roots D and d of a case-sensitive folder shared one state (severity 2, A-3): "same root" is the
   exact spelling (`TreeRestoreState`, `TreeBeforeRead`); a path spelled through the twin
   (`SalTreeRootSpelledOtherwise`, saltests) is revealed only when the file system's identity does
   not say it is another folder. Probe R54 (negative control: D\foo was revealed).
4. The link kind of a folder was cached for a root's lifetime (severity 2, A-4): read from the
   listing's own find data in `TreeReadFolderItems`, cleared at each listing - no extra find per
   reparse folder.
5. A reparse tag of 0 counted as "not a link" (severity 2, A-5): `TreeReparseIsLink` - an unknown
   tag is a link.
6. The re-key of a remembered spelling dropped the explicit-link flag and could read an unreadable
   folder twice (severity 1, A-6): the flag moves first; folders read in this pass are skipped.
7. The stale-row refresh of `TreeRevealMissing` (severity 1, A-7): the row is found by the file
   system's rule and only for a folder that is really gone.
8. The comment of `Expanded` (severity 1, A-8).
9. A folder whose attributes are refused but which can be listed (severity 1, A-9): the classic
   change, as before the reveal.

B (no requirement missing outright):
10. Alt+Shift+Left on an expanded top-level folder collapsed only that folder (severity 3, B-1;
    FR-013, the clarification and the help say the whole tree): any top-level row collapses all.
    Probe R11 extended (negative control: `docs` stayed expanded).
11. The keyboard-shortcuts page lacked the tree keys (severity 3, B-2): a Tree view group; Ctrl+PgUp
    / Ctrl+PgDn, Backspace and Alt+0..9 point to it.
12. A tree refreshes after a pause of 1-10 s, not 200 ms (severity 3, B-3; the deliberate choice of
    rounds 3-4): US4/FR-038/SC-007 and the Assumptions amended; one sentence in the help.
13. With *Remember expanded folders* off the expansion is gone after a view switch, an archive and
    Alt+Left too (severity 2, B-4): FR-021/022/023 and the Assumption amended (the help already said so).
14. Design documents (severity 2, B-5): contract C2 and the plan - plug-ins see only the root's own
    items; data-model section 2 - exact keys. The 8.3 claim was checked: nested items have none
    (`fileswnt.cpp`), the document was right.
15. *Set as Tree Root* is not in the item context menu (severity 2, B-6): T028 corrected (the view
    lists of the Left/Right menus and the Views button; the item menu is the shell's).
16. "Tree" was the only view name without an access key (severity 2, B-7): "&Tree"; pinned letters
    no other view name of the language uses (cs/sk S&trom, de &Baum, fr &Arborescence, nl
    &Boomstructuur, hu &Fa, ro &Arbore, es Á&rbol); merged, `slt --verify` byte-exact.
17. The Views help and page (severity 2, B-8): both help pages name the Tree view; on the page
    *Fixed column width* of Tree's Name column and *Smart mode* are disabled for Tree (they never act
    there).
18. The too-deep edge case (B-9), the F7 dialog at the root (B-10: the classic prompt - the root is
    the panel's path), SC-004's wording (B-12) amended in the spec; `CM_TREE_SHOWEXCLUDED` mapped in
    `salamand.hhp`.
19. SC-001, SC-002 at 150/200 % and SC-006's timings were not evidenced (severity 2, B-11): the spec
    names who measures them; person checks added. Reads run while the program waits, as a classic
    listing does - the wait window and Esc after a second (Assumption added).

Probe run 39: 55 PASS, 0 not PASS, registry identical. Negative controls R11, R53 and R54 failed as expected. `build.cmd full` OK (two stages, translations merged), saltests 289190 / 0, encoding 0, clang-format on the changed lines.

## Review round 9 (two fresh refute-first reviewers: A refuting round 8, B painting, configuration and compatibility)

A (the Esc stop, the dropped key, the link kinds, the re-key and Alt+Shift+Left found correct):
1. "&Tree" clashed with another access key of the Left/Right menu in 7 of 9 languages (severity 3,
   A-1: en Tabs, de/hu *Set as Tree Root*, es Refresh... - two items with one key are only
   highlighted, never run): round 8 had checked the letters against the view names only. Now a
   letter no top-level item of the Left/Right menu uses (the view names, *Set as Tree Root*,
   *Show Excluded Items*, Go To, Tabs, Refresh...), none where every letter is taken: en "Tree",
   cs "Str&om", sk "S&trom", de "Baum", fr "Arb&orescence", nl "Boomst&ructuur", hu "Fa",
   ro "Arbore", es "&Árbol". Checked by a script over the menu template and the `.slt` files: no
   clash with Tree in any language. The other duplicates it lists (cs Přejí&t / Kar&ty, de
   Registerkar&ten / &Typen...) are older than the feature and in the merge's own count (148,
   unchanged) - not touched.
2. A missing folder below the root's twin was handled in the root's tree (severity 2, A-2):
   `TreeRevealMissing` asks the same twin question as `TreeReveal` (`TreePathThroughTwin`); the
   classic change shortens to the twin. Probe R55.
3. The root memory treated the twins D and d as one root (severity 2, A-3): `SameRoot` compares
   the volume by the name rule and the folders below it byte for byte
   (`SalTreeRootsSameSpelling`); another spelling is found apart (`FindFolded`) and taken - or
   replaced on `Put` - only when the identity does not say it is another folder
   (`TreeMemoryFind` / `TreeMemoryPut`). saltests; probe R55 (negative control: d showed D's
   expansion, the missing folder stayed in D's tree).
4. The same root spelled otherwise (C:\Proj, c:\proj) became a new root after round 8's exact
   comparison (severity 2, A-4): `TreeSameRootFolder` - the same spelling, or the same folder by
   identity (unknown = the same); the new spelling is kept. Probe R56 with *Remember* off
   (negative control: the expansion was dropped).
5. A refresh was posted for a folder whose attributes are only refused (severity 1-2, A-5): only for
   "not found".
6. Emptying the width fields on the Views page could store 0 widths into Tree's Name column and
   mark the page changed (severity 1, A-6): the fields are emptied with notifications off. Not
   driven (the dialog; covered by the Views-page person check).

B (no finding of severity 3 or more in painting, configuration or compatibility):
7. *Customize View* and the header's menu opened the Views page on Tree while an archive shows
   Detailed (severity 2, B-1): they open the view shown (`GetShownViewTemplateIndex`); the menus'
   check mark keeps Tree (D2).
8. The Name column's width is a WORD: a tree more than 65,535 px deep wrapped it (severity 1,
   B-2): clamped.
9. A third-party plug-in choosing Brief/Icons for its file system dropped the Tree choice on the
   way back to a disk (severity 1, B-3): `TreeSyncTemplate` returns to Tree from any view
   (`TreeWanted` survives only a plug-in's choice). Not driven (no such plug-in in the tree).

Probe run 41: 57 PASS, 0 not PASS, registry identical. Negative controls R55 and R56 failed as expected (and saltests 3). `build.cmd full` OK, translations merged (no gaps, `slt --verify` byte-exact), saltests 289200 / 0, encoding 0, clang-format on the changed lines.

## Review round 10 (two fresh refute-first reviewers: A refuting round 9, B the tree combined with other features)

A (the root memory's indices, Parse/Serialize, the read order, TreeSyncTemplate's switch, the width
clamp, the Views page flag and the other languages' keys found correct):
1. Slovak "S&trom" still clashed in the Right menu with "Kar&ty" (severity 3, A-1: round 9's script
   read the Left menu only): "St&rom"; the script now reads both menus - no clash with Tree in any
   language in either.
2. `TreeReturnRoot` (leaving an archive below the root) had no twin check (severity 2, A-2): a path
   below the left root's twin is an ordinary change. Not driven (an archive in a case-sensitive
   twin; the twin question itself is driven by R54/R55).
3. `FindFolded` gave only the first record of another spelling (severity 1-2, A-3: twins D and d
   both remembered, the root spelled C:\CS\D): `FindFolded(root, from)`; `TreeMemoryFind` and
   `TreeMemoryPut` ask every such record. saltests.
4. *Choose Columns* was enabled for Brief of a plug-in's file system while Tree is chosen (severity 1,
   A-4): the enabler asks the view shown, as the command does.
5. A folder pending deletion reports "access denied" and gets no refresh from a reveal (A-5): noted
   only - the change watcher refreshes it.

B (swap panels, the other panel's path, tabs, quick search and the filter, selection commands,
drag and drop into itself, viewer next/previous, closing during a read: found correct):
6. The focused item deleted from outside handed the focus to its folder row (severity 3, B-1;
   FR-038 says the next sibling): `RefreshDirectory` first takes the next item of the same folder
   in row order (folders, then files), else the last one before it; only an emptied folder gives
   the focus to the folder. Probe R57 (negative control: the focus went to `src\app`).

Probe run 43: 58 PASS, 0 not PASS, registry identical. Negative control R57 failed as expected. `build.cmd full` OK, translations merged (`slt --verify` byte-exact), saltests 289205 / 0, encoding 0, clang-format on the changed lines.

## Review round 11 (two fresh refute-first reviewers: A refuting round 10, B hunting only severity 6+ across the whole feature)

B found **no defect of severity 6 or more** after tracing every operation, shell, clipboard, drag,
rename, run, plug-in, refresh, cycle and registry route (its list of routes checked is the record of
this round); its lower items are fixed here.

A:
1. The access keys of *Set as Tree Root* (ro "Stab&ilește" vs "F&ile") and *Show Excluded Items*
   (hu "&A kizárt" vs "L&apok") clashed in the Right menu (severity 3, A-1; round 10's script asked
   Tree only): ro "Stabile&ște", hu "megjele&nítése"; the script now checks every string this feature
   inserts against both menus and the Views button - no clash in any language.
2. Folders sorted by name while the files are sorted by time are never reversed, but the sibling
   search compared them with the reverse flag (severity 2, A-2; the classic search below it had the
   same slip since Open Salamander): both use the direction the folders are drawn in. Not driven
   (an option that is off by default; the comparison is the drawing's own rule).
3. A top-level item deleted from outside went to the folder before it, a nested one to its next
   sibling (severity 2, A-3): the sibling search runs for top-level rows too (never the `..` row).
   Probe R57 extended (the root's last folder deleted: the focus goes to the root's first file);
   negative control: it went to `z_empty`.
4. FR-038 and US4 scenario 2 said "next sibling, else the parent": amended to the behaviour (the one
   before it at the folder's end); US4 scenario 1 says "about a second" (SC-007) (A-4).

B:
5. The User Menu ran a command in the system folder when the selection spanned folders (severity
   3-4, B-1): it refuses with `IDS_TREE_MOREFOLDERS`, as the core's operations do (`TreeCommandFolder`
   reports the case by `skip = -1`). Not driven: FR-032 keeps a selection in one folder, so only
   item 6 could reach it.
6. Restoring a tab's selection did not confine it to one folder (severity 3, B-2): it keeps the
   folder of the first item restored. Not driven (a stored selection is written from a confined one).
7. The quick filter's ancestor key folded case (severity 1-2, B-3): exact bytes - a row's relative
   name repeats its folder rows' names byte for byte.
8. The single-item confirmation shows the relative name (B-4): by design (it names the row as shown).

Probe run 45: 58 PASS, 0 not PASS, registry identical. Negative control R57 (top-level) failed as expected. `build.cmd full` OK, translations merged (`slt --verify` byte-exact), saltests 289205 / 0, encoding 0, clang-format on the changed lines.

## Review round 12 (two fresh refute-first reviewers: A refuting round 11, B a conformance sweep of every FR, scenario, edge case and SC against code and evidence)

Neither found a defect of severity 6 or more.

A:
1. Romanian *Set as Tree Root* "Stabile&ște" (round 11) had a key no ANSI code page holds: `LoadStr`
   converts the menu text, the menu drew "Stabile?te", the ș key never matched and "?" ran the
   command (severity 3, A-1): only letters of the code page - ro Show Excluded "Afișea&ză", Set as
   Tree Root "arb&orelui"; the script now checks every feature key against the language's code page
   (cs/sk/hu/ro 1250, the others 1252) and both menus: no clash, no missing letter.
2. Restoring a tab's selection matched names without case, so with twins D and d expanded the
   selection could come back on the twin the user had not selected - and the confinement of round 11
   kept the one drawn first; Restore Selection had the same cause and no confinement (severity 3,
   A-2: a Delete after it acts on another file): in a tree the stored selection is matched exactly
   (rows keep the listings' spelling), and Restore Selection is confined like a tab
   (`TreeConfineToFirstSelected`). Probe R58 (negative control: the selection came back on
   `cs54\d\t58.txt`).
3. US4 scenario 1 said "about a second", SC-007 1-10 s (A-3): amended.
4. Older duplicate keys of the Left menu (hu &Levél/&Lapok, ro Fi&le/P&lăci, feature 078) involve no
   string of this feature: outside its scope (A-4); counted in the merge's 148.

B:
5. A folder below the root that the tree does not show (hidden, filtered, excluded) is not revealed
   but becomes the root (severity 3, B-1, FR-021 said "never re-roots"): the behaviour is kept - showing
   the row would break FR-011 - and FR-021, the help and the spec say so; also Backspace from such a root.
6. Switching to another view and back lost the focused row (severity 3, B-2, FR-022, US3-3):
   `TreeEnter` hands the remembered focus to the refresh while the flat focus is still its top-level
   folder. Probe R12 extended (negative control: the focus stayed on `src`).
7. Esc in the first second of an expansion the user started did not stop it (severity 2, B-3, FR-013
   "at any time"): the grace of review 8 is kept only for a re-read a refresh started; an expansion
   (Right, Alt+Shift+Right, a reveal) counts an Esc pressed after it began. Not driven (no real
   keyboard on the hidden desktop): a person check.
8. The expansion limit is checked between folders and the notice gave the limit, not the rows
   added (severity 2, B-4): the notice gives the rows added; FR-013 and both help pages say a folder is
   always shown whole. Probe R59 (limit 100, three folders of 60: 123 rows, the notice says 123;
   negative control: the notice said 100).
9. Evidence (B-5): R59 drives the limit (SC-006), R15 now asserts the focused row after a restart
   (SC-004); Clear History, the painted chevrons in Dark, 150/200 % scaling, F4/Ctrl+Enter on nested
   rows and other features' probes are person checks or recorded as not driven.
10. PRIVACY.md said Clear History removes the remembered expansion; the folders on the screen are
    remembered again as the user works (B-6): the sentence says so.
11. Shift+Left / Shift+Right did nothing in a tree (severity 1, B-7, FR-017): they scroll sideways
    as in Detailed; help and the keyboard page list Ctrl/Shift+Left/Right.
12. Help gaps (B-8): the `..` row, sideways scrolling and the archive row focused on leaving an
    archive are described.
13. CHANGELOG (B-9): "with *Save history* and *Remember expanded folders*", and F7/Shift+F4 on a file
    row.
14. A hand-edited "Tree Exclude Masks" longer than `MAX_PATH` gave "Error Loading Configuration" at
    every start (severity 1, B-10): the size is read first, as for "Tree State" (review 3).
15. Found by the extended R15 (B-5's evidence gap): the focused row was never stored at exit - the
    exit closes the panels' paths (the listings are released) before the configuration is saved, and
    the save captured the root again with no focused row, replacing the focus captured before
    (severity 4, SC-004, FR-022): the exit captures both panels' trees before it closes their paths,
    and a capture on a released listing keeps the focus last captured. Probe R15 (negative control:
    the stored focus was empty, the restart focused `..`).

Probe run 51: 60 PASS, 0 not PASS, registry identical. Negative controls R58, R12, R59 and R15 failed as expected. `build.cmd full` OK, translations merged (`slt --verify` byte-exact), saltests 289205 / 0, encoding 0, clang-format on the changed lines.

## Review round 13 (two fresh refute-first reviewers: A refuting round 12, B the lifecycle of the remembered tree state; plus other features' probes)

A (exit capture on a cancelled close, the released-listing branch, the NextFocusName handoff, a
pressed Esc before an expansion, Shift+arrows in Detailed, the masks' size check and every key of
the feature's strings found correct):
1. Restore Selection after Change Case (or F6 by case) in a tree missed the renamed items: round 12
   stored the selection exactly (severity 3, A-1, a regression of round 12): `TreeSelectStored` - a
   stored name is its row exactly; one whose spelling no row has any more is the row it matches
   without case, never a twin whose own spelling is a row. Used by Restore Selection and the tab
   restore. Probe R60 (a selected file renamed by case while its tab is inactive comes back
   selected; negative control: it did not) next to R58 (twins).
2. A reveal through several folders read each with its own wait: an Esc between two folders was
   dropped and no wait window showed for the whole reveal (severity 2, A-2, older than round 12):
   one wait around all of them, the reads inside nested; an Esc between two folders stops it, the
   folder reached keeps the focus. Not driven (no real keyboard): the person check of Esc covers it.
3. The menu texts of *Set as Tree Root* and *Show Excluded Items* were loaded through the system code
   page (`LoadStr`): the Romanian "ș" was drawn as "?" in any Windows (severity 1-2, A-3): loaded as
   UTF-8 (`LoadStrU8`), as the view names; their keys stay ASCII and the note says "ASCII".
4. A comment of `TreeConfineToFirstSelected` said "row order" (A-4): corrected.
5. Shift+Left/Right during a quick search in a tree ended the search and did nothing (severity 1,
   A-5): they scroll sideways after ending it, as without a search.

B (the lifecycle of the remembered tree state: tabs, configuration, start, upgrade, Clear History,
Remember off/on, Ctrl+U, every path change and the scroll position found correct; round 12's exit
capture confirmed):
6. Leaving a tree for an archive or a plug-in's file system (Enter on a ZIP, Alt+F1 to an FS) lost
   the focused row of the root: only `ChangePathToDisk` captured the tree, the other routes read the
   focus after the listing was released (severity 3, B-1, FR-022): `CloseCurrentPath` captures the
   tree's state before it releases a disk listing (every route; a refresh keeps its own capture).
   Not driven by the probe (an archive needs the ZIP plug-in's dialogs): a person check.
7. An expanded folder a refresh could not read for a moment (a share gone for a second, access
   denied and allowed again) lost its own expansion and every folder expanded below it, for good
   (severity 2, B-2, FR-038): such folders are kept aside (`Retry`), shown collapsed with the
   unreadable mark, kept in the memory, and read again by the next refresh; a collapse, another root
   or leaving the tree drops them; a folder stopped with Esc is dropped as before. Probe R61 (a folder
   denied for one refresh comes back with its subfolder expanded; negative control: the old code
   showed it collapsed).
8. A folder the tree failed to open (Shift+F7 to a folder that cannot be listed, the panel falls back
   to the parent) was stored as a remembered root with nothing in it and pushed a real one out of the
   ten (severity 2, B-3, PRIVACY "the last 10 folders the tree was rooted at"): a root with no focus,
   no expansion and no earlier record is not stored (`TreeCaptureState`, `TreeBeforeRead`).
9. A downgrade to 0.4.0 and an upgrade again can bring back an expansion cleared meanwhile (B-4,
   severity 1, note only): 0.4.0 keeps a value it does not know - outside this feature's reach.

Measured on the way (probe method, not a defect of the program): R61's first version saw every row
twice. An experiment with the same steps (new folders, then a refresh command) showed it in Detailed
as much as in Tree, and only when the refresh command was sent with `SendMessage` from the probe's
process while the refresh the snooper had started for the new folders was running - a sent message is
delivered at any wait of the panel's thread, and `CM_ACTIVEREFRESH` ends `StopRefresh` and refreshes
inside the running refresh; posted (as a key or the menu does it) the listing stayed single. The code
of that path is upstream's; a key never reaches it this way. R61 posts its refreshes (`Post-Cmd`).

Other features' probes (SC-008): 244's probe ran with the user's own configuration, whose left panel
is in Tree: C16 (Enter on a found folder) and C18 (Right) behaved as the tree's keys do by design
(FR-037: Right/Left end the search and expand/collapse; Enter expands) - the help now says so; the
probes are re-run with both panels in Detailed (`regwrap.ps1`) below.

## Review round 14 (two fresh refute-first reviewers: A refuting round 13, B file operations and commands on nested rows)

B found no defect of severity 6 or more and no route that acts on another file than the row shows
(F5/F6, Delete, rename, F7, Shift+F4, attributes, case, occupied space, pack/unpack, e-mail,
clipboard, Properties, the shell menu, drag and drop, F3/F4, plug-in commands and the refresh
afterwards found correct).

A:
1. Restore Selection and a tab's selection matched a stored name no row spells any more without case
   (round 13 for a rename by case) - a name only gone (moved away, collapsed) looked the same, so in a
   case-sensitive folder its twin was selected and the next Delete offered it (severity 4, A-1):
   the case-insensitive match is taken only in a folder that does not tell names apart by case
   (`SalDirIsCaseSensitive`, read once per folder); there no twin can exist. R58 (twins) and R60
   (a rename by case) keep passing.
2. The capture of round 13 in `CloseCurrentPath` stored the folders a reveal that stopped half way had
   expanded (`cd a\b\.git` with `.git` excluded: `a` and `a\b` came back expanded) - it ignored the
   capture `ChangePathToDisk` makes before the reveal (severity 2, A-2): `TreeCaptureBeforeRelease`
   skips a root already captured for this change.
3. An Esc pressed while the read of an expanded folder hung (a dead share) was polled only after the
   folder had gone into `Retry`, so every later refresh hung on it again (severity 3, A-3): Esc is
   polled before the choice, and the user's stop gives the folder up as before round 13. Probe R62 (a).
4. Collapsing a folder the user had expanded again while it waited for a retry kept the retry: the next
   refresh opened it again (severity 2, A-4): a collapse ends the retry of the folder itself too, and
   an expansion of it ends it at once. Probe R62 (b).
5. A folder that stays unreadable stayed in `Retry` for good, read again at every refresh and after a
   restart, with no way out but Collapse All (severity 2, A-5): the user's own attempt to expand it
   that fails gives it up with what was expanded below it (the way out), and a folder too deep below
   the root (`ERROR_FILENAME_EXCED_RANGE`) is never kept for a retry.
6. Set as Tree Root and Backspace from a top-level row built the new root's record from `Expanded`
   only - folders waiting for a retry were lost (severity 1, A-6): one helper,
   `TreeStoredExpansion`, gives the expansion every record keeps.
7. An Esc that stopped a reveal between two folders (round 13) stayed in the queue and reached the
   panel or the command line (severity 1, A-7): dropped as after a stopped refresh.
8. Help: Enter on a found folder expands or collapses it, Right on an expanded one moves to its
   first item, Left on a collapsed one or a file to the parent (A-8): the sentence says so.

B:
9. Dropping items onto the row of the folder they are in (same tree) moved them into the folder they
   were in (severity 1-2, B-1): such a drop is treated as a drop onto themselves - the stop cursor
   without a modifier, a copy (never a move) with one (`SalTreeIsParentOf`, saltests). Drag and drop is
   not driven by the probe: a person check.
10. Copy Full Path copies the panel's path (the root), not the focused row's folder (B-2): as for
    every view, the command names the panel path; kept.
11. A folder renamed while expanded keeps its old key until the next refresh drops it (B-3,
    informational); older code that passes UTF-8 to `A` APIs outside this feature (B-4): not touched.

Probe method (found on the way): the probe's `Post-Cmd` of round 13 shadowed the library's
function of the same name, so `Open-ByCmd` (F3, Change Directory) sent nothing - the probe's own
function is gone, the library's is used. Two rows assumed the tab a new one was opened from is "the
previous tab"; the user's configuration had another active tab, so R32 compared the wrong tab and the
rows after it ran on that tab: tabs are switched by index (`Tab-New`, `Tab-From`, `Tab-Opened`,
`Go-Tab`), and every row that closes a tab returns to the tab it came from.


## Review round 15

Three independent refute-first reviewers: A refuted round 14, B looked at painting, DPI, themes and
accessibility, C at concurrency and memory safety. None found a defect of severity 6 or more.

A:
1. The fallback of round 14 for a name renamed by case folded the whole relative name, so a stored
   `Lib\a.txt` gone from the rows selected `lib\a.txt` - a file of the twin *folder* (only the row's
   own folder was asked whether it is case-sensitive); and a folder whose case sensitivity cannot be
   told (a share, another file system: `\\wsl.localhost\...`) counted as not case-sensitive
   (severity 3, A-1): only the row's own name is matched without case, its folder part must be
   byte-equal, and only a folder the file system says is not case-sensitive allows it
   (`SalDirCaseSensitivity`, tri-state; "cannot be told" = no). Probe R64 (twin folder `d` made not
   case-sensitive, the same file name in it).
2. Expand Subtree (Alt+Shift+Right) did not follow the retry rules of round 14: a folder that still
   failed stayed in `Retry`, one read kept its entry (severity 1-2, A-2): as `TreeExpand` - a success
   ends the retry, a failure gives it up with what was below it (`TreeRetryGiveUp`, one helper for
   the collapse, the expansion and the recursive expansion).
3. Help and FR-038 said "collapsing it" ends a retry - a folder waiting for one is shown collapsed;
   a collapse *above* it does it; a folder too deep is never kept; the comment on `Retry` said another
   root drops it - it stays in that root's record (A-3, wording): corrected.
4. Two saltests checks passed the length 10 for the 9-character `"src\\app\\x"` (A-4): 9.
5. A reveal (`cd`) that fails through a folder waiting for a retry gives it up (A-5): kept - the
   user's own attempt.

B:
6. With Full Row Select on, the in-place rename (Shift+F6, a click on the focused name) of a nested
   row opened its editor where top-level names start, over the row's chevrons, guides and icon
   (severity 3, B-1): `CFilesBox::GetIndex` adds the indentation to the label in that path too.
   Probe R65.
7. Shift+F6 on a row so deep that its name starts right of the panel's edge created the editor with no
   width - typing was invisible and Enter renamed blind (severity 3, B-2): the panel scrolls sideways
   to the name first (`CFilesBox::ScrollToX`), and `AdjustQuickRenameRect` never makes an editor
   narrower than its minimum (pinned to the panel's right edge). Probe R66 (indentation 12
   characters, 14 levels).
8. The faint guides nearly disappear under High Contrast (B-3, severity 1): as every scheme colour of
   the panel; kept.

C:
9. A message sent by another thread (Find's *Focus*) could be handled inside `QFApply` while a quick
   search was being set up - `WakeupIconCacheThread` peeks messages, `QFActive` was already TRUE but
   `QuickSearchMode` not yet: the tree's guard `if (QuickSearchMode) EndQuickSearch()` let a reveal
   append rows to and sort the filtered view, and the write-back of the view then duplicated and
   leaked names (a double free at the next listing; severity 3, C-1): the icon reader wakes last in
   `QFApply` (after the view, the row map and the focus are complete), and the tree ends a search by
   `TreeEndQuickSearch` whenever `QuickSearchMode || QFActive` (as `ReadDirectory` does). Not
   drivable by the probe (a cross-thread message inside a few milliseconds of one key): reviewed by
   the next round.
10. A nested reveal during the key drain of an outer one can reset the shared stop flag (C-2,
    severity 1, stop state only): kept, noted.

## Review round 16

Two independent refute-first reviewers: A refuted rounds 13 to 15, B took an angle no round had -
how nested rows' names and paths reach the program's other commands (history, hot paths, the other
panel, Change Attributes, Pack, User Menu variables, viewers' next/previous file, Find's Focus, drag
and drop to another program, the clipboard, F2, plug-ins' panel items).

A:
1. Round 15's minimum width of the rename editor (3 item heights, pinned to the panel's right edge)
   applied to every view: in Detailed a short name's editor, in Icons, Thumbnails and Tiles almost
   every editor opened at the panel's right edge, away from its item (severity 6, A-1 - a regression
   of round 15 itself, so fixed here): only in a tree and only when the panel's edge cut the editor.
   Probe R67 (Detailed, Shift+F6 on `a.txt`; failed with round 15's build).
2. A message sent by another thread could still end a quick search inside its own start: the caller
   of `QFApply` then set `QuickSearchMode` with the filter gone - the old prefix search ran until Esc
   (severity 3, A-2): a start whose view is gone does not start.
3. FAT, exFAT and SMB do not answer the per-folder case query, so Restore Selection after a rename by
   case did not work there (severity 2, A-3): FAT and exFAT volumes (a drive-letter path) never tell
   names apart by case and say so; shares stay "cannot be told" (a known limit: such a rename is not
   restored there, nothing wrong is selected).
4. A folder waiting for a retry that the user expanded kept its subfolders in `Retry` - the next
   refresh opened folders the user saw collapsed (severity 1-2, A-4): the user's expansion ends the
   retry below it too; help and FR-038 say the folders inside it are shown collapsed.
5. A comment stood above the wrong function (A-5): moved.

B:
6. Load Selection (and a selection pasted from the clipboard) compared names by the root's case rule,
   also in a nested folder with another rule: in a case-sensitive folder below a root that is not,
   `a.txt` selected its twin `A.txt` too (severity 3, B-1): the focused row's folder's rule
   (`SalDirCaseSensitivity`; "cannot be told" compares exactly). Probe R68.
7. Checked and kept (severity 1-2, B-2 to B-5): Make File List applies the name format to the folder
   part of a relative name (cosmetic; `$(Path)$(FileName)` stays right); the refresh's transfer of
   the selection uses the root's rule, but feature 232's `OldGroupHasExactName` keeps twins apart
   there; a viewer's next/previous file starts anywhere in the folder when the viewed name is gone;
   the other panel greys cut items only directly under the root.

## Review round 17

Two independent refute-first reviewers: A refuted round 16, B took scale and complexity as a whole
(the costs of the tree's algorithms at 100,000 rows and 5,000 expanded folders, memory over a long
session, slow network folders).

A:
1. A reveal passing through a folder kept for a retry (a change of directory, Find's Focus, the return
   from an archive - FR-023) gave its retry up like the user's own expansion: the folders expanded
   below it were lost although the user never touched it; on the return from an archive a second
   failed read lost the whole expansion at once (severity 3, A-1): `TreeExpand(..., byReveal)` - a
   reveal that reads the folder ends only its own retry (the folders below come back with the next
   refresh), one that fails keeps it, unless the user's Esc stopped it or the folder is too deep;
   FR-038 says so. Probe R69 (`cd r69\other` after `r69` was unreadable for one refresh; failed with
   round 16's build).
2. While typing in a tree's rename editor started by the mouse near the panel's right edge, the
   minimum width (round 15) grew the editor past the edge - `AdjustQuickRenameWindow` keeps its
   place (severity 2, A-2): the minimum applies only when the editor is created.
3. Load Selection used "cannot be told = exact" for a nested folder but the panel's own rule
   (`SalDirIsCaseSensitive`, "cannot be told = without case") at the root level (severity 2, A-3):
   one rule, the panel's, for both.
4. The volume check of round 16 ran for `SalDirIsCaseSensitive`'s old callers too - on a mapped
   network drive a round trip at every listing, for the same answer (severity 1, A-4): only
   `SalDirCaseSensitivity` asks the volume.

B:
5. Any write anywhere below the root (also in collapsed or excluded folders: `.git`, `node_modules`,
   build output) makes the tree re-read every expanded folder; with the pause capped at 10 s a tree
   whose refresh takes 16 s (a share) read 62 % of the time, 45 s (a VPN) 82 % (severity 6, B-1).
   Within the feature: the pause stays twice the last refresh's duration up to 2 minutes
   (`REFRESH_PAUSE_TREE_MAX`, saltests), so the panel reads at most a third of the time; SC-007
   amended. The real cure - the watch telling which folder changed and the tree re-reading only an
   expanded one - is a change of the snooper: Inbox (`review:454`).
6. One expand or collapse re-sorts and re-lays out the whole tree, O(N log N) (B-2, severity 3,
   estimated 0.5-1 s at 100,000 rows): measured by probe R70 (see the verification below).
7. Following a link to a dead share ran the cycle check (it opens the target) before the wait window:
   the program froze for the network's time-out without Esc (severity 3, B-3): the check runs inside
   the wait window in `TreeExpand` and `TreeExpandRecursive`. Not drivable (no dead share on the
   machine): reviewed by the next round.
8. Alt+Shift+Right asked every listed folder whether it is a link, also root-level reparse folders
   that can never be below the start - a file-system call each (severity 2, B-4): only folders below
   the start are considered.
9. "Calculate occupied space of all folders" in a tree scans a nested folder once per shown ancestor
   (B-5, severity 2): kept - each row shows its own total, the command has a progress dialog and
   Cancel; a single pass that adds the nested totals is an optimization for later.
10. Quadratic loops over `Retry` (B-6, severity 1-2): a failed folder moves only its own entries
    (no pass over the whole retry list), and `TreeRetryGiveUp` returns at once when nothing waits.
11. An identity key per listed folder at every refresh (B-7, severity 1, 10-30 ms at 20,000 folders):
    kept.
12. Backspace up appended the old root's expansion to the parent's record without removing doubles;
    a failed change to the parent tried again doubled it (B-8, severity 1): names already there are
    not added again.

## Review round 18

Two independent refute-first reviewers: A refuted round 17, B hunted only for defects of severity 6
or more across the feature (destructive commands on nested rows right after an expand, collapse,
refresh, tab switch or re-root; the configuration read by 0.4.0). Neither found one of severity 6+.

A:
1. An Esc during the cycle check of a link (a dead share) did nothing: the read's own wait window
   started afresh and lost it - the user waited through the network's time-out twice, then the Esc
   acted in the panel (severity 3, A-1): one wait window spans the check and the read
   (`TreeExpand`, `TreeExpandRecursive`); an Esc during the check stops the expansion, gives the
   retry up and is dropped. Not drivable (no dead share): reviewed by the next round.
2. One refresh that hung for a moment set a pause of up to 2 minutes for the next change, and a
   pending tree timer survived F5 - a change after F5 joined the old timer (severity 3, A-2): the pause
   follows the shorter of the last two refreshes (`TreePrevRefreshMs`), and every listing read
   (`ReadDirectory`, F5 too) ends a waiting tree timer - the read covers that change. Timing-only:
   reviewed by the next round.
3. A reveal stopped by the Esc polled in round 17's failure branch left that Esc in the queue
   (severity 2, A-3): dropped, as the other stops of a reveal.
4. After a reveal reads a folder kept for a retry, its subfolders open at the next refresh (A-4,
   design): FR-038 says so; kept.
5. Backspace up brought back a folder the user collapsed under the lower root: the parent's old
   record still held it (severity 2, A-5, older than round 17): the parent's entries for the old root
   and below are replaced by its state now. Probe R71 (failed with round 17's build).

B:
6. A reveal found a folder or the target by a match without case in any folder: in a case-sensitive
   folder whose `D` is hidden, `cd D\x` revealed its shown twin `d\x` (severity 3-4, B-1): only in a
   folder that says it ignores case (`TreeFolderIgnoresCase`, "cannot be told" = no); elsewhere the
   classic change shows the real folder. Probe R72 (failed with round 17's build).
7. A tab switch that fell back to another path still applied the tab's stored names, relative to the
   old root (severity 3, B-2): not in a tree (the classic views keep feature 078's behaviour).

## Review round 19

One independent refute-first reviewer of round 18.

1. Round 18's "shorter of the last two refreshes" never worked: the listing of every refresh
   (`InvalidateChangesInPanelWeHaveNewListing`) resets both durations, so the one before was always 0
   and the pause always 1 s - a tree on a share read nearly all the time again, round 17's defect
   (severity 6, regression of the feature itself; fixed in the feature): the duration before is taken
   before the refresh starts; the first refresh after a path change has none (`SAL_TREE_NO_REFRESH`)
   and is followed alone - a pure rule `SalTreeRefreshBasis` with saltests checks.
2. Round 18's gate on the reveal's case fallback refused it on a share, which cannot say whether it
   tells names apart by case: `cd \srv\data\Projects\alpha` re-rooted instead of revealing `Alpha`
   (severity 3, regression of round 18): the listed spelling stands for the asked one when the folder
   ignores case or - a folder that cannot say - when both spellings open the same file by identity
   (`SalPathsAreSameFile`, rule 103); a case-sensitive folder still refuses. Probe R73 on the loopback
   admin share `\localhost\C$` (the case query fails over SMB, measured with fsutil).
3. Backspace up kept the parent's stale record of the old root when the root was typed in another case
   (severity 1): the old root's entries are matched without case unless the parent says it is
   case-sensitive.
4. An Esc during the cycle check of a recursive expansion kept the folder's retry (severity 1): given
   up, as in `TreeExpand`.
5. (test designer A, read while designing) Two spellings of a root whose identity cannot be read
   counted as the same folder - also when it was access denied, not only gone: in a case-sensitive
   folder, `d\foo` under the root `D` with `d`'s identity unreadable revealed and focused `D\foo`,
   and a command acted on it (severity 5): where the two spellings part in a folder that tells names
   apart by case, an unknown identity is two folders (fail closed, rule 098); elsewhere it stays the
   same folder (a folder gone).
6. (test designer A) A `Tree State` value of a wrong registry type shows "Error Loading
   Configuration" once: the program's rule for every value of its configuration (`GetSizeAux`), and
   the value is written back as text at exit - kept.
7. (test designer B, read while designing) The portable edition kept a tree root that is the program
   folder itself as an absolute path: in "Tree State" a root is followed by the field separator U+001F,
   which feature 428's rule did not take for the end of a folder - after the stick moved to another
   letter that root's expansion was lost (severity 2): U+001F ends a folder (never in a file name),
   saltests checks. And `$(PortableDir)` expanded into a longer folder can make a nearly full value
   longer than the program writes; the load dropped the whole memory without a word (severity 2): a
   value is read up to 1 MiB (`SAL_TREE_STATE_LOAD_MAX`) and capped again at the next save.
   Measured: over SMB (`\localhost\C$`) the case query fails with error 50, so a share answers
   "cannot be told". R73 passed with round 18's build too - a negative control that did not fail: the
   refused reveal fell back to the classic change, which returned to the remembered root (FR-023) and
   revealed the folder by the spelling read from the disk - the user saw the same result after one more
   read. The fix stands (one read less, and the reveal no longer depends on the root being remembered);
   R73 guards the result.

## Verification of rounds 15-19

- Full probe (`tree454_probe.ps1`): 67 PASS with round 15's code (r81), 71 PASS with round 17's
  (r86), 73 PASS with round 18's (r90), registry restored and identical each time. With round 19's
  code R1, R32, R33, R46, R53-R56, R60-R64, R69, R71-R73 PASS (r92); the full run follows with the
  extra test phase.
- Negative controls, run on the build before each fix: R64, R65, R66 (r80neg), R67, R68 (r82neg),
  R69 (r85neg), R71 and R72 (r87neg) failed as they should. R73 did not fail (see round 19, item 2:
  the classic change returned to the remembered root and revealed the folder) - kept as a guard.
- Measurement R70: a tree of 40,053 rows, one expand 521-547 ms and one collapse 133-166 ms (Debug).
- R60 failed once (r75) and passed in every later run (four targeted runs and the full runs r81, r86,
  r90): recorded as not reproduced.
- Other features' probes with round 16's build: 244 (45 rows, 0 FAIL), 346 (13 PASS), 280 (30 PASS),
  312 (31 PASS and 2 known PAGE failures: feature 449 moved Ctrl+Shift+G to L, commit e0b1557d - not
  this feature).
- `saltests`: 289,223 checks, 0 failed (round 19: `SalTreeRefreshBasis`, the portable U+001F rule).
- Build `BUILD SUCCEEDED`; clang-format clean on the changed lines.

## Review round 20

One independent refute-first reviewer of round 19.

1. The tree's refresh pause did not apply in an inactive window: a change reported there took only
   the program's inactive delay (20 times the last inactive refresh, at most 10 s), and the first
   change after a deactivation was read at once - a tree on a share re-read most of the time while
   the user worked in another program (severity 6, round 17's defect in the background; fixed in the
   feature): a tree watching its subtree waits at least its own pause there too (the shorter of its
   last two refreshes, doubled, up to 2 min), counted from the later of its last refresh and the last
   inactive one. Probe R74 (the hidden desktop is always inactive; seam 12 adds 15 s to a refresh's
   measured duration): the next change is not read within 15 s, and it still appears.
2. Round 19's fail-closed rule for twins looked only at the first byte where two spellings differ: a
   difference in case higher up ("C:\cs\d" against "C:\CS\D", or the drive letter) hid the parting in
   the case-sensitive folder (severity 5): every folder in which the spellings part is asked
   (`SalTreePartingFolders`, saltests checks: two partings, the drive letter alone, UNC).
3. A refresh that moved the panel elsewhere (the root deleted) kept the old root's duration as the one
   before (severity 1): only a refresh of the same path keeps it.
4. Backspace up on a share that cannot say whether it tells names apart by case erased the parent's
   record of a twin (severity 1): there the old root's entries are matched by identity.
5. The reveal's identity check followed links: a listed link `d` to `D` counted as the asked `D`
   (severity 1): the entries themselves are compared.
6. (full probe r93 after round 19) R43 and R42 failed: since round 19 a long "Tree State" is read, and
   with *Remember expanded folders* off a stored value was still taken into the memory at the start
   (it had been hidden by the old "over-long = ignored" rule) - inert while the setting stays off, but
   turned on during the session it brought back roots of a session that kept none (severity 2): the
   value of the panel and of each tab is read only by the same rule that writes it
   (`SalTreeStoresState`, FR-042). R75 covers the long values with the memory on: 40,000 characters
   are read (the root kept, the invalid entry dropped), over 1 MiB ignored, no box either way.
7. (probe) The block of R42/R43/R56 turned the memory off and never back on, so every row after it in a
   full run ran with the memory off, and a run of selected rows found the program stopped: the block
   restores the user's value and starts the program again.

## Review round 21

One independent refute-first reviewer of round 20; nothing of severity 6 or more.

1. The viewer's next/previous file forces a delayed inactive refresh before it enumerates the panel's
   names (`WM_USER_ENUMFILENAMES`); round 20's tree pause armed the timer again on that forced pass, and
   the viewer took the old listing - it could open a deleted file or skip a new one for up to the pause
   (severity 4, regression of round 20): the forced pass skips the tree's pause
   (`InactiveRefreshForced`). Probe row: see the extra test phase (the viewer is driven there).
2. Backspace up on a share asked the identity of the old root once per remembered entry - thousands of
   network opens on the UI thread for a large expansion (severity 3): asked once per spelling.
3. In an inactive window a tree whose root was deleted moves on after its pause, not at once - the
   active window has done so since round 3 (severity 2, kept: one rule for both).
4. A share that gives no file ids keeps the parent's old entries spelled otherwise after Backspace up,
   and never reveals by another spelling (re-roots instead) - fails toward keeping and toward the
   classic change (severity 1, kept).
5. A hand-written root with forward slashes (`//srv/share`) is not taken for UNC by the parting rule;
   it fails open as before, and the program never writes such a root (severity 1, kept).

## Extra test phase (before the merge): property-based checks of the pure rules

Two independent test designers proposed new angles (techniques not used so far; user journeys and
environments). First of them: `TestTreeView454Props()` in saltests - an xorshift generator (seeds 454,
1, 2), 39,976 checks in about 4 s, with a shrunk counterexample on failure. Properties: P1 the root
memory's round trip against an independent model of the parser's normalization; P2 the byte cap
(never exceeded, kept records a prefix with their entries' ancestors); P3 `SalTreeStateForRegistry`
idempotent and capped on random and damaged input; P4 the relative-name laws (depth, parent, last
component, IsUnder, IsParentOf, SameFolder, RelValid, split/join); P5 roots (RelOfPath under case
changes by the name rule, UNC against drive, RootsSameSpelling reflexive, symmetric, transitive); P6
`SalTreeBuildOrder` (a permutation, ".." first, parents before children, contiguous subtrees, folders
before files, orphans last, twins D/d); P7 the stateful list (Put, RemoveAt, Find, FindFolded,
Serialize+Parse against a model); P8 the refresh pause (exact 64-bit model, monotone, bounds, DWORD
edges); P9 the portable token round trip on "Tree State"-like values. No property failed; each was shown
to fail with a deliberately wrong model (a cap of 9, files before folders, 3x instead of 2x, ...). The
designers' readings found the twin-identity, portable U+001F and long-value defects of rounds 19-20.

## Verification of rounds 20-21

- Full probe r97 (round 20's code): 76 PASS, 0 not PASS, registry restored and identical. Round 21's
  code: R1, R14, R45, R46, R54, R55, R71-R74 PASS (r98).
- Negative control R74: with the inactive-window rule switched off in a scratch build the second change
  appeared after 2.0 s (FAIL); with it on after 30.0 s (PASS).
- `saltests`: 329,204 checks, 0 failed. Build `BUILD SUCCEEDED`; clang-format clean on changed lines.

## Review round 22

One independent refute-first reviewer of round 21, plus every caller that expects an immediate refresh
(all send wParam 0 and never wait for the tree's pause - only the snooper's reports, the icon reader's
replay of one, and the two delay timers do). Nothing of severity 6 or more.

1. The viewer's forced refresh marked "forced" for both panels: the other panel's snooper report handled
   in a nested message loop of that refresh (an error box on a share) skipped its tree pause (severity
   1): the mark names the panel's window and is taken once by its own refresh.
2. The viewer waits while a slow tree is re-read for its next/previous file (the refresh is forced
   synchronously; before round 20 it had usually run in the background) - the listing it gets is
   correct; the program's old rule ("the viewer will wait") - kept (severity 2).

## Extra test phase: model-based walk, soak, twin identities (test agent G1)

A test agent built four new kinds of tests (all in `probe/`, sharing `tree454_lib.ps1`; two Debug-only
seams: op 10, a machine-readable dump of the rows, and op 11, a barrier that waits until the panel is
idle; `contracts/probe-seam.md`):

- `tree454_model.ps1` - a model-based random walk: a reference model of the tree (expansion, focus,
  root, twins, links, deletions and creations from outside) against the program's dump after every
  step; deterministic mode (the walk changes the disk only between steps) and live mode (changes while
  the panel reads); a failing walk is shrunk to a minimal replay log.
- `tree454_twinid.ps1` - twins D/d in a case-sensitive folder under a root that ignores case, with
  readable and unreadable identities (icacls denies listing and reading attributes, measured first).
- `tree454_soak.ps1` - 25 minutes of expand / collapse / re-root / refresh / quick search cycles,
  sampling handles, GDI and USER objects, threads, private bytes, CRT blocks and bytes, and the median
  expansion time.
- `tree454_iconrace.ps1` - refreshes while the icon reader is outside its sleep section (Debug seam
  `TC_PROBE_SLOW_SYNCROOT_QUERY` slows the sync-root query by 250 ms).

Results on round 21's build: walks det seeds 2, 3 and live seeds 11, 12 PASS; det seed 1 crashed at
step 272 (D1); twin-id 10 PASS, 7 FAIL (D2-D4); soak FAIL on handles (D5) and CRT bytes (D6). Negative
controls failed as they should (a walk with a wrong mask model fails at step 0; the soak with `-Neg`
fails; the twin rows V0/V1 differ from V2).

1. **D1 - a crash in the icon reader (severity 7, seen once).** "Index is out of range (index = 0,
   Count = 0)" at `Dirs->At(i)` in the overlay loop of `IconThreadThreadFBody`, during a refresh after
   the focused folder was deleted from outside. Cause (by reading; the seam did not reproduce it in 700
   refreshes): feature 059 leaves `ICSleepSection` around the sync-root query and re-enters it without
   looking at `ICSleep` - a `SleepIconCacheThread()` of the panel in that window goes through at once,
   the panel replaces `Files`/`Dirs`, and the reader goes on with them (the `IconOverlayDone` loops and
   the first item). The defect is feature 059's; the tree's subtree watch makes the refreshes, and so
   the window, far more frequent - fixed here: after the query the reader touches nothing of the
   listing and goes to sleep when the panel asked for it.
2. **D2 - a refresh moved the focus to a twin (severity 5, tree only).** Root `b` ignores case, `b\cs`
   does not and holds `D` and `d`; the focus on `cs\D`, any refresh: the focus went to `cs\d` - the old
   focus was looked up by the root's case rule, the first name equal by case won. Shrunk by the walk
   from 374 to 11 steps. Fixed in `RefreshDirectory`: the exact spelling first, another spelling only
   where the listing ignores case.
3. **D3 - Find's Focus focused the twin's file (severity 5, also in Detailed).** The panel shows
   `cs\D`, Find's Focus on `cs\d\foo.txt`: `D\foo.txt` got the focus - the "panel already shows that
   folder" shortcut compared the paths by case. Fixed: the exact spelling, or another spelling with the
   same identity; otherwise `ChangeDir`.
4. **D4 - two spellings counted as one root when neither identity nor case rule could be read
   (severity 5, tree only).** Listing denied on `b` and `cs`, reading attributes on `cs` and `cs\d`:
   the case rule of `cs` reads -1, the identity of `d` cannot be read; Change Directory to `cs\d` with
   `foo.txt` from the root `cs\D` kept `cs\D` and focused `D\foo.txt` (Detailed went to `cs\d`).
   Review 19's rule failed closed only for a folder known to tell case (1). Fixed: a parting folder
   whose rule is not known to ignore case (1 or -1) makes them two folders. Variant V1 (the rule reads
   1) had passed since round 19.
5. **D5 - one handle leaked per icon-reader cycle (severity 3, all views).** `CfGetSyncRootInfoByPath`
   (and `...ByHandle`) leaves a kernel handle open per call - measured outside the program: +200
   handles over 200 calls, for a folder outside a sync root (0x80070186) and on a volume without the
   filter (0x80070001). The soak grew by 25,350 handles in 25 minutes. Fixed: each reader thread
   remembers the answer per folder for a minute (`salsyncrootcache.h`, saltests
   `TestSyncRootCache454`).
6. **D6 - CRT bytes grew by about 480 B per soak cycle at a constant block count (severity 2,
   suspected).** Not localized here; handed to the next test agent (localize, decide tree or not).
7. **L1 - FR-015 against FR-020 (severity 1).** Backspace from a root that is a link focuses the link
   row collapsed - FR-020 asked for the previous root expanded, FR-015 for links expanded only by an
   action on them. The spec now says the link stays collapsed (going up is no action on it).

Harness defects fixed by the agent on the way: culture-dependent number comparison in PowerShell, a
`reg add` of an empty value that blocked the first twin run (registry restored by hand, identical),
link pairs in the pair checks, a live-mode listing failure the watch never reports (ACL changes).
NOT DRIVEN: twins over `\\localhost\C$` (SMB does not open either twin of a case-sensitive folder:
`Exists` is False for both); keyboard and clipboard (the hidden desktop).

## Review round 23

One independent refute-first reviewer of round 22's change and the fixes of D1-D5 (the sleep protocol of
the icon reader read through every exit and re-entry; every caller of the root rule). Nothing of
severity 6 or more; no regression of the classic views on local disks.

1. The sync-root leak was slowed, not removed: one handle per minute per busy panel (severity 2). The
   common answer, "no sync root", is now kept for ten minutes (a sync root found, for one).
2. A focused row below the root, deleted from outside, still went by the case-folded fallback to its
   twin in a case-sensitive folder (as before D2; severity 3): a row below the root folds only where its
   own folder is known to ignore case; otherwise the FR-038 sibling search decides.
3. Find passes the folder with a trailing backslash: with D3's exact comparison the shortcut needed the
   identity every time, and a server without file ids (WebDAV) re-read the panel and lost the selection
   (severity 2): the same spelling is compared by `SalTreeRootsSameSpelling` (a trailing separator and
   the volume's case do not count).
4. On a share whose identities cannot be read, two spellings of one root now count as two roots (the
   expansion is not carried over when the root is typed in another case; re-root instead of reveal) -
   the accepted fail-closed direction of round 21 (severity 1-2, kept).

## Verification of round 22, the test phase fixes D1-D5 and round 23

- G1's tests again on the fixed build: twin-id 17 PASS, 0 FAIL, 1 NOT DRIVEN (7 FAIL before the
  fixes - the negative control); the shrunk K1 replay PASS; walks det seeds 1, 2, 3 x 400 PASS (seed 1
  had crashed at step 272); live seeds 11, 12 x 200 PASS; icon race (seam, 6,000 files, 150 refreshes)
  PASS; soak 10 min, 1,113 cycles: handles +5 over cycles 100-1,100 (before: about +9,600 for the same
  number), GDI 0, USER -3, threads -8, expansion median x0.99 - CRT bytes +483,200 (D6, open).
- Full probe: 76 PASS, 0 not PASS. After round 23: R1, R14, R45, R46, R50, R53, R71-R74 PASS; twin-id
  again 17 PASS. Every run: registry restored and identical.
- `saltests`: 329,226 checks, 0 failed. Build `BUILD SUCCEEDED`.

## Extra test phase: both panels, churn, the root vanishing, heap (test agent G2)

A second test agent built `tree454_g2.ps1` (B3 the root or its parent deleted or renamed from outside,
tree against Detailed, active and inactive; B4 F5/F6 between two trees, Swap Panels and back; B5 F2 and
F6 of an expanded folder, renames and moves from outside, a case-only rename; V5 the viewer's Next
while a long tree pause waits), `tree454_churn.ps1` (B1: 51 `git checkout`s in 60 s of a repository of
a few thousand files under the root, inactive and - Debug seam 14, the window taken as the foreground
one - active, also with about 2,900 rows expanded) and `tree454_heap.ps1` + `tree454_heapdiff.py`
(Debug seam 13: CRT heap and HANDLES table dumps). Every test with a negative control that failed
(B3 5 FAIL, B4 6, B5 8, churn FAIL; V5.next FAIL - Next skipped the new file - in a scratch build without
round 22's `InactiveRefreshForcedWnd`).

Results: B3 30 PASS (the tree goes to the nearest existing folder like Detailed, no box; Back to a
vanished root gives one "Error Changing Directory" in both views), B4 8 PASS, B5 9 PASS (a renamed or
moved expanded folder comes back collapsed - allowed), V5 4 PASS, churn PASS (reading 1-4 % of the
time, 30 refreshes inactive and 58-60 active in 60 s, the rows equal to the disk 0.1-1.8 s after the
churn, 120 expanded folders kept). No product defect of the tree.

1. **D6 - the Debug heap grew by about 480 B per soak cycle (severity 1, Debug only, not the tree's).**
   `DrawFocusRect` (`fileswn4.cpp`) selected `HANDLES(GetStockObject(NULL_BRUSH))` at every paint of the
   focus: the Debug handle monitor registers each call and stock objects are never released, so its
   table grew without bound (+574 entries in 60 cycles of Detailed too). Fixed at every per-paint site
   (`fileswn4.cpp`, `editwnd.cpp`, `gui.cpp`, `salamdr2.cpp`, `toolbar3.cpp`): a stock object selected
   for painting is not registered; the fonts taken once (and deleted through HANDLES) keep it. Soak
   after the fix: 704 cycles, CRT bytes -108, CRT blocks -1, handles -15 - PASS (before: +483,200 B
   over 1,000 cycles); the negative control was the agent's scratch build without HANDLES on that line.
2. **Harness: probe operations sent by `SendMessage` reached the panel inside a refresh** (its nested
   wait for the reading) and saw a listing being rebuilt - 2 of 60 checks of a churn row, and probably
   one lost expansion of G1's runs. A real key or click is posted: the lib now posts the action
   operations and waits on the barrier (op 11), and posts the dump and waits for its `END` line. G1's
   tests re-run with the changed lib: unchanged results.

NOT DRIVEN: churn on a slow network drive (only seam 12's simulated slowness); real window activation
(posted `WM_ACTIVATEAPP` and seam 14 instead).

## Extra test phase: faults in the tree's reads, reentrancy, WebDAV (test agent G3)

A third test agent added Debug-only probe seam 15 (`contracts/probe-seam.md`): faults injected into
`TreeReadFolderItems`, the one place that lists a folder for the tree (expansion, recursive expansion,
reveal, the re-read of the expanded folders by a refresh) - an error at once, a listing that breaks off
after N entries, a delay per entry, a hang before the listing, the user's Esc after N entries, for a
number of reads; op 10's dump gained an `A` line (tree folder reads, hits per rule). Release builds are
unchanged (everything under `_DEBUG`).

- `probe/tree454_a5.ps1` (A5, 44 rows, 1.9 min): expansion under ERROR_ACCESS_DENIED, PATH_NOT_FOUND,
  NETNAME_DELETED, BAD_NETPATH, NOT_READY and a listing broken off after 0-2 entries; recursive
  expansion with a faulted folder inside and with the start folder faulted; refresh with many folders
  expanded and one or two faulted (kept for a retry, back with the next clean refresh); a fault that
  comes and goes over 10 refreshes; 10 s idle with a folder kept for a retry (0 reads, 0 refreshes,
  active and inactive); re-root, Backspace up and reveal through a faulted folder; a slow read stopped
  by Esc in an expansion, a refresh and a recursive expansion; a dead share (4 s hang per read) with
  the root changing every 1.5 s. 44 PASS; the negative control (`-Neg`, the expectations inverted) failed
  in every row that has one (20 FAIL).
- `probe/tree454_a3.ps1` (A3, 22 rows, 3.5 min): messages that reach the tree while its thread is busy
  in a slow read (checked: WM_NULL not answered within 150 ms) - a snooper change, a change in the other
  panel's tree, posted keys (Down x3, Left), Set as Root, Detailed and back, a new tab and its close,
  WM_CLOSE during an expansion and during a refresh; nested message loops - the recursive expansion's
  limit notice with a slow refresh, a view switch, a second recursive expansion (a nested notice), a tab
  close and WM_CLOSE behind it; the reveal's "Error Changing Directory" box with a refresh, a view switch
  and a new tab behind it; the configuration dialog with a slow tree refresh inside its loop. 22 PASS;
  `-Neg` failed in 6 of the 6 rows that have a negative branch.

No crash, no fatal window, no box per unreadable folder (FR-016), no stale rows, no retry loop. Findings
(none of severity 6 or more; handed to the lead):

1. An Esc during a refresh's re-read of one slow expanded folder gives up every expanded folder not yet
   read in that pass (breadth-first after it), not only the stopped one - 9 expanded folders became 2
   (`TreeReadExpanded`, the `todo[k]` erase loop); they are not kept for a retry either (severity 3,
   tree only; the code comment calls it intended, FR-038 names only the stopped folder).
2. A folder kept for a retry on a dead share is read again by every refresh: with the root changing,
   the panel hung 4 s per refresh, 41 % of a 49 s window (the pause rule holds it there; Esc gives the
   folder up) (severity 2-3, tree only, within the design of rounds 13 and 17-20).
3. Keys typed while a tree read is stopped by Esc are dropped with the Esc (`PeekMessage` over all keys
   of the thread in `TreeExpand`, `TreeExpandRecursive`, `WM_USER_TREE_DROPKEYS`) (severity 1, intended).
4. WM_CLOSE posted while the limit notice is open is ignored; the program exits on the next one
   (severity 1, not the tree's: the main window during a modal box).
5. A reveal through a folder the tree cannot read falls back to the classic change and re-roots at the
   target (FR-021's fallback; no box) - recorded.

NOT DRIVEN: B2 WebDAV - the WebClient service is stopped (manual, ETW trigger start), `sc start` is
refused without administrator rights, and opening `\\localhost@18454\dav` with the local test server
(`specs/103-.../probe/davnorm.py`, bound to 127.0.0.1, stopped after the check) does not start it; the
trigger was not fired by hand (it would change the machine's service state until a reboot). The
configuration dialog changing the tree indent or the limit during a read: the main thread does not
dispatch messages inside a tree read, so a dialog's change can only apply between reads. The wait
window's Close button (its hit test needs a real cursor position): the seam's Esc goes through the same
`Cancelled()` path.

Decisions on G3's findings (lead):

1. Kept, the spec made explicit (FR-038): the user's Esc during a refresh stops the whole refresh - the
   folder being read and the expanded folders not read yet come back collapsed. Kept for a retry, each
   of them would hang the next refresh again on a share that stopped answering (the user would press
   Esc once per folder, refresh after refresh); stopping is the user's choice to have the reading end.
2. Kept (rounds 13, 17-20): the pause after a refresh (twice its time, up to 2 min) bounds the share of
   the time spent reading; the user's Esc during the read gives the folder up (A5 row F11 shows it).
3. Kept (review 8): the Esc that stopped a read must not act again (close a viewer, clear a quick
   search); keys typed behind it during the hang go with it.
4. Not the tree's (a modal box of the main window); recorded only.
5. As specified (FR-021's fallback).

WebDAV (B2) becomes a line of the manual-checks item (a tree root on a WebDAV share: expand, refresh,
Backspace up, reveal, the server stopped while folders are expanded).

## Extra test phase: names, configuration fuzz, 0.4.0, portable, Release, layout (test agent G4)

A fourth test agent added `probe/tree454_g4names.ps1` (A2, 132 rows: names with leading and trailing
spaces and dots, emoji, NFC/NFD twins, combining marks, RTL, a lone surrogate, `#%;&][-`,
`$(PortableDir)`, `nul`, `COM1`, `"con "`, 255-character Latin/CJK/emoji names, deep chains, a junction
with an odd name, case pairs Σσς, İiIı, ßẞ, Ǆǅǆ, K and the Kelvin sign, ﬀ in folders that ignore and that
tell case; every row's name against `FindFirstFileW` and its file id - no row opens another file, no
cut name), `tree454_g4cfg.ps1` (A7, 57 rows: the feature's values with wrong types, empty, the load
limit and one byte over, embedded NULs, invalid UTF-8, out-of-range numbers, records with `..`,
absolute, UNC or other-drive entries, duplicates, truncated records, portable tokens in the installed
edition), `tree454_g4compat.ps1` (B6: this build, the installed 0.4.0, this build again, both orders),
`tree454_g4portable.ps1` (B7: the portable edition built into scratch, the folder moved and run from a
`subst` drive), `tree454_g4release.ps1` (B8: Release against Debug, stored state and timings) and
`tree454_g4layout.py` (the Tree View page in the 8 enabled languages, also the two-line label
`layout_check.py` skips). Negative controls failed as they should (names: a translated name 7
violations, a removed row 5; cfg `-Neg`; B6 two different snapshots 3 differences; layout `--neg` 20).
The probe seam's ops 6-8 buffer was too small for 255 CJK or emoji characters (cut mid-character, Debug
only): now `2*SAL_MAX_PATH_UTF8`.

Results: A2 132 PASS; A7 56 PASS, 1 FAIL (item 3); B6 7 PASS, 1 FAIL (item 1); B7 5 PASS (`Path` and
`Tree State` stored as `$(PortableDir)\data`, a root outside stays absolute, root, expansion and focus
follow a move and a `subst` drive, HKCU untouched); B8 4 PASS, no difference in behaviour, medians at
about 40,000 rows Release/Debug: collapse of 1,000 rows 36/155 ms, expansion 177/407 ms; layout 0
problems.

1. **0.4.0 drops the tree of the inactive tabs (severity 2).** 0.4.0 rewrites the `Tabs\N` keys without
   `Tree` and `Tree State`; back in this version the active tab (the panel's own key) returns in the
   Tree view, the inactive ones in Detailed. 0.4.0 cannot be changed; FR-041 asks only that 0.4.0 opens
   the configuration without an error. The spec's edge case now says what comes back.
2. **A panel 0.4.0 left in Detailed comes back in the Tree view (severity 1-2).** The stored pair
   (`View Type`, `Tree`) cannot tell 0.4.0's choice from this version's Tree view - in the same edge case.
3. **A remembered root "C:" or "C:x" was taken for absolute (severity 1).** It never matched a real root
   but took one of the 10 places for good. Fixed: a root is `X:\...` with a drive letter, or UNC; saltests
   check "C:", "C:x", "1:\x", "::\x" dropped (and the property P1's model follows); A7 again 57 PASS.
4. Not the tree's: a value of a wrong type shows "Error Loading Configuration / Unexpected value type"
   before the main window (the program starts and writes the right type at exit); for a REG_QWORD the
   text says "(234) More data is available" (`GetValueAux` checks the size before the type) -
   recorded (severity 1).

NOT DRIVEN: inline F2 rename with typed text (the rename dialog was driven by WM_SETTEXT); a person's look
at the Tree View page in each language (measured only); the portable edition on a share and on a real
second drive (only `subst`).

## Review rounds 24-25

- Round 24 (severity 4): `RefreshDirectory` matched the old focus and the FR-038 parent fallback by
  the folded name only when the panel's folder ignores case; in a tree the rows' parent folders can
  tell case apart while the root does not (and the reverse). Now the exact spelling first, then every
  folded candidate whose parting folders all ignore case (`TreeSpellingsSameItem`, fails closed on
  an unknown answer). Severity 2: `CSalSyncRootCache` held `std::wstring` keys - a heap allocation per
  lookup on the icon thread; now a fixed 280-wchar buffer, a longer path is not cached (saltests).
- Round 25 (harness): the model walk's `$tabGone` skip decodes `\uXXXX` in the box text and never
  treats a shortened path (`...(N)...`) as gone.

## The maintainer's report: an empty folder shows the expander until it is opened (2026-12-06)

Measured: a collapsed empty folder drew the chevron; it vanished only after a click (the folder was
listed, `TreeNoteListed` put it in `KnownEmpty`). FR-007 said "a folder known to be empty shows
none" - true to the letter, wrong for the user: the arrow promises content that is not there.

Fix: `TreeProbeFolders` looks into every collapsed folder row (`TreeFolderHasShownItem`: the first
entry the tree would show - the same filter as the expansion, factored out as `TreeEntryShown`;
stops at the first one) and keeps the answer in `ProbedEmpty`, consulted by `TreeMayExpand`. It
runs at the end of `TreeReadExpanded` (before the listing is first painted: no chevron flashes),
after every `TreeRelayout` (expansions, collapses) and continues in slices of 120 ms posted as
`WM_USER_TREE_PROBE` (shown rows first). A refresh (the subtree watch sees a file created in a
collapsed folder) clears `Probed` and looks again. Only on a local volume (fixed, removable, RAM
disk); a share or a CD keeps the old rule (looking in could stall the panel - spec FR-007
amended). Not looked into: links (target anywhere), cycles, unreadable and retried folders, cloud
placeholders whose content is not local (`OFFLINE`, `RECALL_ON_OPEN`, `RECALL_ON_DATA_ACCESS`:
listing may download). An error answers "cannot tell" - the chevron stays.

Probe R76: `e76\empty76` (empty) has no expander before it is opened, `only76` (holds an empty
folder - a row) and `full76` (a file) keep theirs; a file created in `empty76` brings its expander
back with the refresh: PASS. Negative control: the same build with `TreeProbeFolders` returning at
once - R76 FAIL (`empty noexp=False`), as before the fix.

## Review round 26 (the empty-folder expander)

An independent refute-first reviewer read the change above and rounds 24-25 (no build, no run).
Seven findings, all fixed:

1. Severity 7: with nothing expanded `TreeReadExpanded` returned before the probe - Alt+1 on a
   folder, a new root, a refresh of a flat tree never looked into anything (the maintainer's very
   case; R76 expanded first and missed it). Now called before that return too; probe R77 (tree
   opened at the folder itself, nothing expanded).
2. Severity 5: answers survived a change of what is shown (Ctrl+H, the panel's filter, the masks,
   *Show excluded*): a folder with only hidden files kept "empty" after hidden files were shown.
   The rules are stored with the answers (`TreeProbeRules`); another rule set drops them all. R77
   toggles Ctrl+H both ways.
3. Severity 4: `TreeRemoveUnder` kept `Probed` / `ProbedEmpty` of the rows a collapse removed - a
   subfolder changed meanwhile showed its old answer when shown again. Erased with the rows.
4. Severity 4: a slow or failing removable drive was looked into folder after folder with no way to
   stop it. A single look that takes 300 ms or more, or fails with another error than access denied /
   not found / too long, turns looking off for that root (`ProbeOff`, until another root); after the
   user's Esc stopped a refresh's reads nothing is looked into.
5. Severity 3-4: every refresh looks into every collapsed folder again. Measured first whether the
   folder's time in the parent's listing could tell what changed: creating a file in a folder did not
   change it (NTFS updates that copy lazily; deleting did) - so it cannot. Instead the slices run on a
   timer (`IDT_TREEPROBE`, 50 ms each): a timer comes after the user's input, the keys never wait for
   more than one slice.
6. Severity 3: a reveal (Find's *Focus*, a path typed below the root) opened level after level, each
   with a slice. During a reveal the looking is deferred to the timer (`ProbeDefer`).
7. Severity 2: the "slice queued" flag was set even when posting failed. Now set from `SetTimer`'s
   result (the posted message `WM_USER_TREE_PROBE` is gone).

Confirmed fine by the reviewer: one filter for the expansion and the look (`TreeEntryShown`), twins
keep their own answers, keyboard expansion does not depend on the expander, no `A` API, paths never
cut, rounds 24-25 correct.

## Review round 27 (the empty-folder expander, after round 26)

1. Severity 7: Alt+1 from Detailed with the default configuration (no exclusion masks, nothing
   remembered for the root) does not refresh - `TreeEnter` took the "nothing to read" branch and
   looked into nothing: the maintainer's case was still open. R77 missed it because the probe sets
   `Tree Exclude Masks` for the whole run (masks force a refresh). `TreeEnter` now looks into the
   folders in that branch; probe R78 (masks removed, Detailed -> CM_TREE, no further step): PASS;
   negative control (the call commented out): R78 FAIL, `empty76b noexp=False`.
2. Severity 5: after `ProbeOff` the old "empty" answers stayed for the session on that root. Turning
   looking off now drops every answer (`TreeProbeStop`): the old rule, the chevron until opened.
3. Severity 3: the rules were checked only when looking in - an Esc that stopped a refresh after
   Ctrl+H kept answers of the old rules, and a queued slice still ran. `TreeProbeCheckRules` runs at
   the start of every `TreeReadExpanded`; a stopped refresh calls `TreeProbeStop` (kills the timer,
   drops the answers). During a quick search the slices walk the full listing (`QFFullDirs`, read only,
   rule 244), so no folder keeps an old answer when the search ends.
4. Severity 3: a huge folder with nothing shown (a filter `*.txt` over 200,000 pictures) was read
   whole in one look and its time taken for a slow drive. One look reads at most 2,000 entries
   (`TREE_PROBE_MAX_ENTRIES`: "cannot tell", the chevron stays); only the first answer of a folder is
   timed for the slow-drive rule.
5. Severity 2: any odd error of one folder turned looking off for the root. Only device errors do now
   (`TreeProbeDeviceError`: not ready, disconnected, I/O, CRC, time-out, media changed, ...).
6. Severity 1-2: `MyGetDriveType` ran per slice - cached per root; every slice rescanned from the
   first folder - a cursor (`ProbeCursor`) continues where the last slice stopped.
7. Severity 1: `TreeNoteListed` drops an old "empty" answer of a folder listed with items (no flash
   when it is collapsed again).

R76, R77, R78: PASS on the build with these fixes (`r78.log`).

## Review round 28 (the empty-folder expander, after round 27)

1. Severity 6 (caused by this feature - fixed here): with nothing expanded the snooper watched the
   root alone; a file created in a folder answered "empty" never brought its chevron back (a false
   "empty" without end). Measured first (`flatwatch.ps1` in the session's scratchpad): a
   `FindFirstChangeNotification` of the root without the subtree flag reports neither a file created
   nor one deleted in a subfolder (3 s each, no notification). The subtree is now watched also while
   any folder is answered "empty" (`SnoopTreeWatch`); the answers switch the watch from the timer
   (`ProbeWatch`), never inside a listing. Probe R79 (nothing expanded, a file written into the empty
   folder): PASS; negative control (the answers left out of the watch's condition): R79 FAIL,
   `after noexp=True`.
2. Severity 5: folders below a link the user expanded (FR-015, a share behind it) were looked into on
   the UI thread. Not any more (`TreeBelowExplicitLink`).
3. Severity 4: one slow first answer turned looking off for the session; a virtual drive answering in
   50-299 ms never did. Now off after one answer of 300 ms or three of a slice's length in one listing
   (`ProbeSlow`), and the switch expires after a minute at the next listing.
4. Severity 2-3: after the user's Esc stopped a refresh, the next expansion looked into everything
   again. `ProbeStopped` holds until the next listing.
5. Severity 2: the drive's kind was cached across listings - now read once per listing.
6. Severity 1-2: a tab switch (`TreeEnter` without a refresh allowed) looked into the old tab's rows -
   only with a refresh allowed now. Not changed (severity 1): a slice repaints the whole list.
7. Severity 1-2: old "empty" answers are looked into first in every new listing (a folder that
   gained content gets its chevron back before any other folder is looked into).

## Review round 29 and the redesign of the looking

No finding above severity 5; two (severity 4-5) showed the design was wrong, so it changed:

1. Severity 5: a single "empty" answer turned on the subtree watch of the whole root - on `C:\` (an
   empty `C:\PerfLogs`) the panel refreshed about once a second for as long as it showed the tree; and
   every refresh looked into every collapsed folder again (20,000 folder rows on a busy volume: the
   slices ran most of the time). Redesign: an answer stays while the root and the rules of showing
   stay - a refresh looks only into new rows; a folder answered "has items" keeps its chevron even if
   emptied later (FR-007's old rule, never a false "empty"); the folders answered "empty" are looked at
   again every second by a second timer (`IDT_TREEPROBE_EMPTY`, `TreeProbeRecheck`, in slices; an
   empty folder answers in microseconds) - a file created in one brings its chevron back within a
   second; answers of folders no longer shown collapsed are forgotten at the end of a round. The
   subtree watch follows the expansion only again (round 28's coupling removed).
2. Severity 4-5: the first pass over old "empty" answers was O(answers x rows) (`TreeFindItem`) - gone
   with the redesign (the recheck walks the rows once per round).
3. Severity 4: slices ran during the snooper's suspend mode (a file operation working on the tree) and
   inside the modal boxes of `ReadDirectory` (arrays half read). `TreeProbeAllowed` waits while
   `SnooperSuspended > 0` or `TreeReadDirectoryDepth > 0` (an RAII counter at the start of
   `ReadDirectory`).
4. Severity 3: answers could not be renewed without a subtree watch - the recheck needs none.
5. Severity 2: `TreeNoteListed` kept the "empty" answer of a folder whose expansion failed (its
   unreadable mark hidden) - erased on every listing that was not cancelled.
6. Severity 2: a root that became a share keeps no answers (`TreeProbeAllowed` drops them); a pending
   reveal re-arms the slice timer at 100 ms, not 10; `ProbeStopped` is reset on another root and on
   leaving the tree.

Probe R79 also checks the root is watched alone (`snoopRec 0 -> 0`). R76-R79 PASS; negative control
(the recheck disabled): R76 FAIL and R79 FAIL (`after noexp=True`).

## Review round 30

No lasting false "empty" found. Six findings, all fixed:

1. Severity 5: the 1 s recheck walked every row (and every "empty" folder) - unbounded on thousands of
   empty folders, also with the window minimised. It looks only at the rows on screen (from the top
   row, 200 rows; a row scrolled into view is looked at by the next round) and not while the main
   window is minimised.
2. Severity 4: `ProbeSlow` added up over hours of rechecks, and `ProbeOff` expired only at a listing
   (an idle tree watched flat may not refresh for long). `ProbeSlow` is reset per recheck round;
   `ProbeOff` expires after a minute in `TreeProbeAllowed`, and a ProbeOff arms the recheck for just
   after that minute, which looks into the rows again.
3. Severity 3: the call at the end of the listing was held by the listing's own depth counter - every
   new row was first painted with a chevron. The listing's own call (depth 1) is let through.
4. Severity 3: "has items" answers stayed for rows that left the listing - a folder deleted and created
   again empty under the same name kept its chevron. `TreeProbePrune` forgets answers of rows no longer
   listed (once per listing). Probe R80: PASS; negative control (the prune disabled): R80 FAIL
   (`again noexp=False`).
5. Severity 2: a stop without "later" (not a tree, not a disk, a share) could keep "empty" answers
   that nothing renews - dropped now; collapse-all drops them with the looks.
6. Severity 1: the recheck's cursor and pruning between slices could flash a chevron - gone with
   finding 1 (no cursor, no pruning in the recheck).

## Review round 31

No compile error, timer loop or recursion. Findings, all fixed:

1. Severity 4: after looking was turned off, the recheck timer stayed armed for the minute; a new root
   or Alt+2 / Alt+1 within it could not arm a sooner one - a folder answered "empty" there kept no
   chevron for up to a minute after it gained content. `TreeProbeRecheckLater` keeps the due time
   (`RecheckDue`): a sooner one replaces a later timer.
2. Severity 4: the per-round reset of `ProbeSlow` made the "three slow looks" rule unreachable in the
   recheck - a FUSE-like drive reported as fixed froze the panel for up to 300 ms every second. A
   folder looked at again was empty (it answers in microseconds): one recheck look of a slice's length
   turns looking off at once; the reset is gone.
3. Severity 2-3: chevrons flashed on empty folders before the look (`RefreshListBox` paints at once):
   `TreeRelayout` looks before it paints; Alt+1 without a refresh looks before the first paint
   (`SelectViewTemplate`); collapse-all keeps the answers until the new look renews them.
4. Severity 2: with `ProbeOff` set and its timer killed (an Esc), looking could stay off past the
   minute in a quiet folder - a refused call while off arms the recheck for the rest of the minute.
5. Severity 1: the recheck reset the slow count the look before had just made - gone with 2.
6. Severity 1: the listing depth was global - a box of the other panel's listing held this panel's
   looks. It is per panel now (`TreeListingDepth`).

## Review round 32

Round 31 held (the look before the paint uses valid row maps and the same top row). Findings, all
severity 3 or lower, fixed:

1. Severity 3: one recheck look of a slice's length (`GetTickCount` granularity, a loaded machine)
   turned looking off and brought every chevron back for a minute. A slow recheck look keeps the
   answer, ends the round, and the next round comes after 5 s (`TREE_PROBE_RECHECK_SLOW_MS`); only a
   look of 300 ms or a device error turns looking off.
2. Severity 2: `GetTickCount` read twice could wrap the delay to weeks (`SetTimer` clamps) and block
   every sooner recheck. Read once; a delay is capped at 2 minutes.
3. Severity 2: the looks covered 200 rows from the top - a taller panel (a portrait 4K screen) left
   rows on screen without a look. At least a screen (`TreeProbeScreenRows`).
4. Severity 2: Alt+1 from Icons / Thumbnails / Tiles painted chevrons before the look. The look runs
   before either branch of `SelectViewTemplate` (not when the masks make `TreeEnter` read again); a top
   index of another view (a pixel offset) is not used as a row.
5. Severity 1-2: the paint may scroll to the focus - the page around the focused row is looked into
   first too.
6. Severity 1: the Alt+1 look was wasted when the masks make `TreeEnter` refresh - skipped then (a
   remembered expansion of the root still costs one wasted slice; severity 1, left).

### The full suite on the round-30 build (2026-12-06)

walk det 6/6, live 4/4, twin 17 PASS / 1 NOT DRIVEN, probe 81 PASS. G2 50 PASS, 1 not PASS:
`V5.control` - zz1 was held back by the long pause. The timeline showed one refresh before the slow
ones where the passing runs had two: the rule takes the shorter of the last two refreshes, and a
panel whose only earlier listing was not a measured refresh has none to compare - the pause was the
slow refresh's, as the rule says. The control depended on an incidental refresh; it now makes a
measured fast refresh itself (`pre.txt`) before the seam slows the next ones. Not a product change.
R70 (40,000 rows) spends about 20 minutes in the probe's own parsing of the dump - no log line meanwhile;
a watchdog's stall alarm there is not a hang (the dump file keeps growing).

## Review round 33

One severity-3 finding, fixed with the severity-1 ones:

1. Severity 3: a recheck round always started at the top row - a row that answered slowly every time
   (backoff) or the slice's end on a busy machine cut every round at the same place, and the rows
   below were never looked at again (a lasting false "empty"); and the slow look's answer was thrown
   away. A round now starts where the last one stopped (`RecheckNext`: the slow row goes last), and a
   slow answer is used before the round backs off.
2. Severity 1: pass -1 (the page around the focus) was skipped when the focus fell inside a top of
   another view (a pixel offset that passed the clamp) - it runs whenever there is a focus.
3. Severity 1: `TreeRelayout` looked around the old focus - it passes the focus its paint will show.
4. Severity 1: the recheck looked twice after it brought looking back (`TreeProbeFolders` then its
   own round) - it returns after `TreeProbeFolders`, which arms the slices and the recheck.

## Review round 34

No lasting false "empty", no loop. Findings, fixed:

1. Severity 3: a drive slow again after its minute off (a dying stick, a virtual drive reported as
   fixed) froze the panel once a minute for as long as the tree showed it. The off period doubles each
   time looking goes off again on the root (1, 2, 4, 8, 16 minutes); a full round of looks without going
   off, or another root, resets it.
2. Severity 2: round 33's focus row built the whole display order on every listing (where pass -1 never
   runs, and the sort throws the map away) - computed only for the shown-first passes.
3. Severity 2: one slow look made the next recheck wait 5 s - on a loaded drive the rows on screen were
   looked at again one per 5 s. The pace drops only after two slow rounds in a row; otherwise the slice
   time cuts the round and the next comes after a second.
4. Severity 1: pass 1 walked every folder row (two string allocations each) on every call, also with
   all of them looked into. `ProbeAllDone` skips it until a listing or an expansion adds rows or an
   answer is forgotten.

## Review round 35

`ProbeAllDone` checked against every path that adds rows or forgets an answer (quick search, reveal,
`TreeRemoveUnder`, the root memory, refreshes, `TreeEnter`, collapse, recursive expansion): none leaves
it set over a folder not looked into. The escalation's reset cannot happen without a full round. Findings:

1. Severity 3: under a sustained load (every recheck look 50-299 ms) the rows found empty on screen
   were looked at again one per 5 s - a file created in the last of 20 got its chevron after about
   100 s. Three slow recheck rounds in a row (about 11 s) now turn looking off as a slow look does
   (`TreeProbeGoOff`, with the escalation): the answers are dropped and the chevrons come back.
2. Severity 1: `RecheckSlowRounds` and `RecheckNext` carried over to another root - reset with the
   other state (another root, leaving the tree, `TreeProbeStop`).
3. Severity 0-1: comments said "a minute" / "until another root"; round 32's 2-minute cap of a delay
   became 20 minutes in round 34 (the longest time off is 16 minutes).

## Review round 36

Round 35's order (count, go off, stop, re-arm), the rotation and the off cycle hold. Findings, fixed:

1. Severity 4: the look that turned looking off could erase the last "empty" answer (a file had been
   created in the folder) - the stop then repainted nothing (it painted only while answers were left)
   and the row stayed without its chevron until something else painted it. Dropping the answers now
   always repaints a shown tree.
2. Severity 1: the escalation reset after any full round, also one with slow looks (few rows) - it
   resets only after a round without a slow look.
3. Severity 1: a slice checked its time before its first look - on a starved CPU slices could repeat
   without progress. Every slice looks at least once.
4. Severity 1: the drive's kind stayed cached over Detailed and Alt+1 (a letter mapped again in
   between) - forgotten when the tree is left.
5. Severity 0: three slow rounds take about 6 s, not 11 (comment and round 35 above).

## Review round 37

No lasting false "empty", no repaint storm, no loop. Findings, fixed:

1. Severity 2: `ProbeSlow` counted slow first looks per listing, but expansions are not listings - three
   unrelated hiccups over hours of a quiet root turned looking off. Three slow looks count only within
   10 s of each other (`ProbeSlowAt`).
2. Severity 1: the escalation reset after a round that looked at nothing (a listing finding every row
   looked into) - it resets only after fast looks since looking came back and none slow
   (`ProbeLooksSinceOff`, `ProbeSlowSinceOff`, cleared by going off, another root and leaving the tree).
3. Severity 1: Alt+1 without a refresh looked twice (`SelectViewTemplate`, then `TreeEnter`) - `TreeEnter`
   does not when a slice is queued or every folder is looked into.

## Review round 38

Round 37's `TreeEnter` skip and the escalation's reset hold (every way out of the tree clears
`ProbeAllDone`; `ProbePosted` follows `SetTimer`). One finding, fixed:

1. Severity 2: `ProbeSlow` was still cleared at every listing - on a slow virtual drive with an
   expanded folder under churn each refresh added one or two slow looks and the count never reached
   three. The listing no longer clears it (the 10 s window does; round 28's "in one listing" is now
   "within 10 s"); going off clears it.

## Review round 39

No crash, no timer loop, no lasting false "empty". Findings, fixed:

1. Severity 3: a folder "empty" for the tree but full of items it hides (a panel filter `*.pdf` over a
   photo archive, a folder per day of hundreds of pictures) was read whole again every second - each
   look's first answer is fast, so neither the backoff nor the slow-drive rule saw it, and the panel
   hiccupped once a second. A folder answered "empty" after 64 or more hidden entries
   (`TREE_PROBE_HEAVY_ENTRIES`) is looked at again every 5th round (`RecheckHeavy`); FR-007 says so.
2. Severity 1: `ProbeSlow` carried over to another root since round 38 - reset there and when the tree
   is left.
3. Severity 1: the slices polled at 10 Hz during a file operation - 2 Hz while the snooper is suspended
   (a reveal and a listing keep 100 ms: they end soon).

## Review round 40

One finding of severity 4, fixed with a severity-1 one:

1. Severity 4: a heavy round cut by the slice's time saved where it stopped, but the next (normal)
   round skipped the heavy rows and cleared the place - every heavy round started at the top again and
   heavy rows low on the screen were never looked at (45 photo folders on screen: a PDF saved into the
   40th never brought its chevron back). A cut heavy round is now continued by the next round from
   where it stopped until it gets through (`RecheckHeavyPending`), and heavy rounds come every 5 s by
   the clock (`RecheckHeavyAt`), not every 5th round (listings arm extra rounds).
2. Severity 1: `RecheckHeavy` was not pruned with the rows - `TreeProbePrune` prunes it.

## Review round 41

No row on screen is skipped forever any more. One finding of severity 3, fixed with a severity-1 one:

1. Severity 3: heavy work over one slice kept a heavy pass pending for ever - every round read heavy
   folders (the 1 Hz hiccup back) and the cheap rows shared their rotation (a truly empty folder's
   chevron after up to about 16 s). A round is now two passes: the cheap "empty" rows first, from their
   cursor (`RecheckNext`), every second; then, with what is left of the slice, the heavy rows of the
   rows really on the screen (not the 200-row minimum) from their own cursor (`RecheckHeavyNext`); a
   heavy pass that gets through sets the next one 5 s later (`RecheckHeavyAt` at its end).
2. Severity 1: the recheck could be cut before its first look (a row map rebuilt first) - every round
   looks at least once.

## Review round 42

Two findings in round 41's pass B, fixed:

1. Severity 4: pass B ran only when pass A was not cut - on a drive that answers each read in 1-5 ms
   (an rclone / WinFsp mount reported as fixed) with a few hundred empty folders on screen, pass A was
   cut by the clock every round and the heavy rows were never looked at again; and pass B shared pass
   A's one-look guarantee, so it could be cut before its first look for ever. A heavy pass due now
   takes half the slice (pass A the other half), has its own one-look guarantee, and is held back only
   by a slow look in pass A, never by the clock.
2. Severity 3: a continued heavy pass wrapped over all visible rows, so a cut pass could never get
   through (the 1 Hz hiccup back). It goes forwards from its cursor and gets through at the last
   visible row.
3. Severity 0-1: the heavy cursor and pending flag are reset with the others (another root, leaving the
   tree, `TreeProbeStop`); a heavy pass is due only while heavy answers exist; the comment says 5 s.

## Review round 43

Round 42's loop holds (budgets, cursors, one look per pass, progress after scrolling). Findings, fixed:

1. Severity 3: pass A walked the 200 rows a first look covers, not the rows on screen - on a 1-5 ms
   drive with many empty folders below the screen a visible folder's chevron came back after up to
   20-40 s. Both passes go over the rows really on the screen; a row scrolled into view is looked at by
   the next round.
2. Severity 2: a slow look at the last visible heavy row left a cursor one past the window - the pass
   started again instead of getting through. That cursor now ends the pass.
3. Severity 2: a heavy look with a fast first answer but a long read was never slow - with 40 heavy rows
   of 100 ms a pass took 40 s with a hiccup every second. A recheck look that reads for a slice's length
   sets the pace like a slow first answer (two such rounds: every 5 s; three: looking goes off and the
   chevrons come back, the old rule).
4. Severity 1: a round can make two looks (one per pass) - bounded, left.
5. Severity 1: the heavy cursor and pending flag are reset when the answers are dropped; `TreeRemoveUnder`
   erases the heavy key.

## Review round 44

Round 43 holds (the tree is one column; `GetEntireItemsInColumn` is at least 1). One finding, fixed:

1. Severity 3: a heavy folder whose read takes a slice's length (an rclone / WinFsp mount, two photo
   folders under `*.pdf`) set the recheck's pace until looking went off, and since such a read never
   counted as slow the time off reset after the next round - the empty folders' chevrons flipped every
   ~66 s for ever. Such a folder is now answered "cannot tell" (it keeps its chevron, the old rule) and
   is not looked at again; another look that reads that long still sets the pace and now also keeps the
   time off from resetting.

## Review round 45

Round 44 holds (a "cannot tell" folder flows through every later branch correctly; no flip-flop).
Nothing above severity 2; fixed:

1. Severity 2: one passing slow read (a cold cache) made a heavy folder "cannot tell" for the root's
   whole session - such keys (`ProbeUnsure`) are looked at again at the next listing.
2. Severity 1-2: pass B's heavy reads just under a slice were neither slow nor "cannot tell" - a recheck
   judges a heavy read against half a slice (pass B's share).
3. Severity 1-2: the first look read up to 2,000 entries of every folder row, also far off the screen -
   thousands of heavy folders on a cold disk kept the panel busy for minutes. Rows off the screen
   (pass 1) are read up to 256 entries; more is "cannot tell" for now (`ProbeCapped`), and such a folder
   is looked at whole once it is on the screen (passes -1/0; after a listing the next slice does it,
   after the sort and the paint).
4. Severity 0-1: a listed folder's heavy key is erased with its "empty" answer.

## Review round 46

Round 45's re-arm cannot loop (the queued slice is `shownFirst`). Findings, fixed:

1. Severity 3: a capped key was erased from `ProbeCapped` in the skip test, before the slice's time check
   - a slice cut there lost it and the folder kept a false chevron for the session. The skip test only
   reads the set; the key is erased right before the look.
2. Severity 3: a capped folder scrolled into view while the tree was idle was never looked at whole
   (passes -1/0 run only after a listing or relayout). The 1 s recheck now also runs while capped
   folders exist; a capped folder among the rows on the screen sends one slice, whose passes -1/0 read
   it whole.
3. Severity 2: a first look and a look again judged a heavy read against different times (50 / 25 ms) -
   a heavy folder of 25-49 ms flipped its chevron at every listing. One threshold (half a slice).
4. Severity 1: `ProbeCapped` / `ProbeUnsure` are pruned with the other answers and erased by
   `TreeRemoveUnder`.

## Review round 47

Round 46 holds (no spin on a capped folder: every slice it sends removes one; the 1 Hz scan reads
nothing from the disk). Nothing above severity 2; fixed:

1. Severity 2: a folder "cannot tell" after one slow (cold) read kept its chevron until the next
   listing, which an idle tree may never get. Such a folder on the screen is looked at once more 5 s
   later (`ProbeRetried`); slow again - final until a listing.
2. Severity 1: an off-screen look with a final answer erases the folder's capped key; collapse-all and
   `TreeNoteListed` erase capped / unsure keys too.

## Review round 48 - clean

Nothing above severity 1 in round 47 or in the whole probe mechanism (no lasting false "empty", no slice
loop, no idle timer faster than 1 Hz, no crash, no compile error). By the maintainer's rule of
2026-12-06 (a round with only severity 1-3 findings: no more fixing, the findings go to the Inbox and
the run closes) the rest is recorded in the backlog item
`tree-view-leftovers-of-the-empty-folder-look-after-review` and not fixed here:

1. Severity 1: `TreeNoteListed` does not erase `ProbeRetried` - a folder twice "cannot tell", expanded
   and collapsed empty, keeps its chevron until the next refresh.
2. Severity 1: a `ProbeUnsure` holding only retried keys keeps the 1 Hz recheck (a scan of the screen
   rows, no disk reads) until a listing.
3. Severity 2 (since round 45): on a drive reported as fixed that reads slowly every time (rclone /
   WinFsp), each refresh reads the on-screen "cannot tell" heavy folders again - a hiccup per refresh,
   bounded.

## The model walk on the round-44 build: a sent key inside a refresh (harness)

`tree454_model.ps1 -Mode det` seed 3 failed once at step 198 (`COLLAPSE: Left on the expanded
root\café left it expanded`); 29 shrink runs of the same steps passed, and two other runs met other
one-off violations on the same folder (`EXPAND` right after a refresh, `SETROOTBACK`). Not
reproducible = timing. The probe code reads folders without dispatching any message (no
`PeekMessage` / wait window on that path), so a key cannot run inside a look. The walk still sent its
keys with `SendMessage` (`Tl-Keys`): a sent key is handled inside a nested wait of a refresh running
then (the snooper's, delayed by the tree's refresh pause) and acts on a listing being rebuilt, whose
end restores the old expansion - the hazard G2 found for the other operations and cured by posting
them. The looks only changed when refreshes happen. A real key is posted. The walk now posts its keys
(down and up) followed by a barrier (`Tl-PostKeys` in `tree454_lib.ps1`); the other suites keep
`Tl-Keys` (their reentrancy rows send keys into busy reads on purpose).

## Final verification (the build of rounds 45-47, 2026-12-06)

- Debug build BUILD SUCCEEDED; saltests `329229 checks, 0 failed`; `check_encoding.py --strict`
  `TOTAL: 0 finding(s)`; `build.cmd full` BUILD SUCCEEDED; `python -m translate.slt --verify`
  306 files, round-trip byte-exact.
- Suite v38 on the hidden desktop: model walk `-Mode det` seeds 1-6 x 400 steps 6/6 PASS (keys posted),
  live walk seeds 11-14 4/4 PASS, both panels (G2) 51 PASS, probe R76-R80 (empty folders) 5 PASS;
  registry restored identical after each.
