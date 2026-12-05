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
