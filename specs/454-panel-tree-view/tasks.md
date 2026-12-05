# Tasks: Tree view mode in the panel (Alt+1)

**Input**: Design documents from `specs/454-panel-tree-view/` (plan.md, spec.md, research.md §8,
data-model.md, contracts/tree-view.md, quickstart.md)
**Tests**: pure rules get `saltests` checks (project rule, "Put pure decisions in a header under
`src/common/` with saltests checks"); GUI rows go to the hidden-desktop probe.

## Format: `[ID] [P?] [Story] Description`

## Phase 1: Setup

- [x] T001 Create `specs/454-panel-tree-view/fix-log.md`. Record the baseline measurement there: `python tools/check_encoding.py --strict`, `build.cmd` (Debug x64), the `saltests` count, and Alt+1 doing nothing today (the template 0 guards in `src/fileswn2.cpp:1113,1128`)
- [x] T002 [P] Record decision D3 (keep `..`), D2 (Tree chosen vs active) and D10 (the drag box is not started in Tree) in the Assumptions of `specs/454-panel-tree-view/spec.md`

## Phase 2: Foundational (blocking)

- [x] T003 Create `src/common/saltreeview.h` (header-only, UTF-8-BOM) with pure functions:
  - `SalTreeDepth`, `SalTreeLastComponent`, `SalTreeParentLen`;
  - `SalTreeIndentPx(chars, avgCharW, smallIcon)`;
  - `SalTreeIsUnder(rel, folder)` (whole components, ordinal CI);
  - `SalTreeRevealOrReroot(root, target)` → relative path or "outside";
  - `SalTreeTargetFolder(focusRel, focusIsDir, focusIsUpDir)`;
  - `SalTreeOneFolder(parentLens...)`;
  - `SalTreeBuildOrder(...)` (parent grouping + DFS over a comparator);
  - `CSalTreeState` serialisation / parse / LRU (data-model §5), `SalCfgPageIndexFrom453`
- [x] T004 Add `TestTreeView454` to `src/saltests/saltests.cpp` covering every T003 function:
  - edges: empty, the root, deep nesting, an `..` component rejected, cap dropping whole entries;
  - order: DFS order with a reversed comparator;
  - LRU: an 11th root evicts the oldest;
  - remap: page 13 stays, page 14 → 15.

  Register the test in the `saltests` main.
- [x] T005 Lift the template-0 guards:
  - `IsViewTemplateValid`, `SelectViewTemplate` (mode for index 0 = vmDetailed + tree active, only on disk; else template 2 + `TreeWanted`) and `GetNextTemplateIndex` (wrap from 0..9) in `src/fileswn2.cpp`;
  - `FillViewModeMenu` in `src/mainwnd3.cpp`;
  - the Views page guards in `src/dialogs4.cpp`;
  - `SalTabRecordClamp` keeping 0 in `src/common/saltabs.cpp` + the existing saltests;
  - the Alt+1 handlers in `src/fileswn0.cpp`, `src/editwnd.cpp` and `src/mainwnd3.cpp` reaching index 0
- [x] T006 Rename template 0 to "Tree" (`IDS_TREE_VIEW`, `IDS_TREE_VIEW_NAME` in `src/lang/texts.rc2`). Give its default columns name only and mode VIEW_MODE_TREE in `src/salamdr4.cpp`. Add `english_fallback` markers per §2.13
- [x] T007 Add tree members to `CFilesWindow` in `src/fileswnd.h`:
  - `TreeWanted`, `TreeExpanded`, `TreeUnreadable`, `TreeRowToItem` / `TreeItemToRow`, `TreeRootMemory`;
  - `IsTreeActive()`, `TreeItemOfRow()`, `TreeRowOfItem()`.

  Create `src/fileswnt.cpp` and add it to `src/vcxproj/salamand.vcxproj` (+ filters)
- [x] T008 Add configuration values to `CConfiguration` in `src/mainwnd.h` / `src/mainwnd2.cpp` (load/save/defaults, clamps):
  - `TreeIndentChars`, `TreeIndentGuides`, `TreeRememberExpansion`, `TreeExpandLimit`;
  - `TreeExcludeMasks` (CMaskGroup), `TreeShowExcluded`.
- [x] T009 Add `FontCharAvgWidth`: measure it with `FontCharHeight` in `src/mainwnd1.cpp`, declare it next to it

## Phase 3: User Story 1 - See a folder as an expandable tree (P1) 🎯 MVP

**Goal**: Alt+1 shows the root as a tree; expand/collapse by keys and mouse; correct drawing.
**Independent test**: quickstart rows R1, R2, R6, R7, R8, R12.

- [x] T010 [US1] Extract the per-item builder of the disk branch of `ReadDirectory` in `src/fileswn3.cpp` into a helper that both the root listing and an expanded folder use:
  - name, ext of the last component, size, attributes, time;
  - hidden, link, archive, association;
  - the filters, and the icon-cache entry.
- [x] T011 [US1] Implement in `src/fileswnt.cpp`:
  - `TreeReadFolder(rel)` (append one folder's items with relative names, unreadable → mark);
  - `TreeReadExpanded()` (called at the end of the disk `ReadDirectory`, breadth-first, skipping reparse folders unless explicitly expanded, cycle check by file identity).

  All Dirs/Files changes under `QFSuspend` / `SleepIconCacheThread`
- [x] T012 [US1] Build the display order in `src/fileswnt.cpp`: `TreeRebuildRows()` using `SalTreeBuildOrder` with the panel comparator on last-component shallow copies. Call it from `SortDirectory` (`src/fileswn3.cpp`), `QFApply` / `QFRestoreArrays` (`src/fileswn0.cpp`), expand and collapse
- [x] T013 [US1] Map row ↔ item at the list box boundary in `src/filesbx1.cpp`:
  - `PaintAllItems` / `PaintItem`, `GetItemRect`, `EnsureItemVisible(2)`, `PredictTopIndex`, `IsItemVisible`;
  - `GetIndex` (returns the item);
  - `GetVisibleItems` users in `src/fileswna.cpp`.

  Do not start the drag box in Tree (`src/fileswn9.cpp` / `src/filesmap.cpp`)
- [x] T014 [US1] Draw in `DrawBriefDetailedItem` (`src/fileswn4.cpp`):
  - the indent (`SalTreeIndentPx`);
  - the chevron › / ⌄ in the row's text colour (none for `..` or a folder known empty);
  - the guides (faint; the focused row's branch stronger; off by the option);
  - the unreadable mark;
  - the last component as the name text.

  The Name column width includes the indent (`src/fileswn2.cpp` widths)
- [x] T015 [US1] Expand / collapse in `src/fileswnt.cpp`:
  - `TreeExpand(item, explicitUser)` and `TreeCollapse(item)` (collapse clears the selection inside);
  - `TreeToggle`;
  - `TreeExpandRecursive(item)`: limit `TreeExpandLimit`, Esc via the message queue / `UserWantsBreak`, never through links, a notice at the limit;
  - `TreeCollapseAll`.

  Each keeps the focus by relative path
- [x] T016 [US1] Keys in `src/fileswn0.cpp`:
  - Right: expand, or go to the first child;
  - Left: collapse, or go to the parent row;
  - Alt+Shift+Right / Left;
  - Up/Down/PgUp/PgDn/Home/End in row space;
  - Enter on a folder: toggle (`src/fileswn2.cpp` Execute);
  - Num * stays "invert selection".
- [x] T017 [US1] Mouse in `src/fileswn9.cpp`: a click on the chevron toggles, Alt+click recurses, a double-click on a folder toggles
- [x] T018 [US1] Refuse a plug-in's `SetViewMode(VIEW_MODE_TREE)` in `src/salamdr4.cpp` (`CSalamanderView::SetViewMode`). Make `GetViewMode` report TREE only when a disk tree is shown

## Phase 4: User Story 2 - Work with files in the tree safely (P1)

**Goal**: every command reaches the item shown; new items land in the target folder; selection in one folder.
**Independent test**: quickstart R3, R4, R5 (twins at the root survive).

- [x] T019 [US2] Implement `TreeScope` in `src/fileswnt.cpp`: the folder of the selection or the focus, plus last-component names. Add `TreeTargetFolder()` (FR-033 → full path)
- [x] T020 [US2] Confine the selection to one folder (`src/fileswn0.cpp`, `src/fileswn1.cpp`, `src/fileswn9.cpp`):
  - Insert, Space, Shift ranges, `+` / `-` / `*`, Ctrl+A and Ctrl+click act on the focused row's folder;
  - selecting in another folder clears the old one.
- [x] T021 [US2] Rename and quick rename (`src/fileswn5.cpp`): edit the last component, build the source and target in the item's folder, and refocus by relative path
- [x] T022 [US2] Copy/move target name (`src/fileswn6.cpp` `BuildScriptMain`, `src/fileswn8.cpp` `FilesAction`):
  - the target name is the last component;
  - the source path is the item's folder for change case;
  - a relative target typed by the user resolves against the scope folder.
- [x] T023 [US2] F7, Shift+F4, paste and a drop on empty space go into `TreeTargetFolder()`, and the dialog names the folder (`src/fileswn5.cpp`, `src/fileswn9.cpp`, `src/shellsup.cpp`). A new item in a collapsed folder expands it and gets the focus. The other panel copying into a tree panel targets the same folder (`src/fileswn8.cpp`)
- [x] T024 [US2] Shell context menu, clipboard copy/cut, drag-out and properties use `TreeScope` (`src/shellsup.cpp`). A drop on a folder row goes into that folder (FR-034)
- [x] T025 [US2] Pack / unpack, change attributes, convert, email, occupied space: verify that path + name or a scope folder is used (`src/fileswn7.cpp`, `src/fileswn5.cpp`, `src/fileswn8.cpp`). Fix the sites that take `Name` as one component
- [x] T026 [US2] Quick search in Tree keeps the ancestors of matches (`src/fileswn0.cpp` `QFApply`)
- [x] T027 [US2] Disable Compare directories while a panel shows a tree (`src/mainwnd3.cpp` enablers + command). Ctrl+Enter inserts the relative path (`src/fileswn1.cpp`/`editwnd.cpp`). The command line's working folder stays the root

## Phase 5: User Story 3 - A project root that stays where I put it (P2)

**Goal**: re-root, reveal, Backspace, archive fallback, info line.
**Independent test**: Ctrl+PgDn re-roots; Backspace on a top-level row goes up with the old root expanded; Change Directory inside the root reveals.

- [x] T028 [US3] Re-root in `src/fileswnt.cpp` + `src/fileswn0.cpp`:
  - `TreeSetRoot(rel)` via Ctrl+PgDn and *Set as tree root* (`CM_*_TREESETROOT`, in the view lists of the Left/Right menus and the Views button - review 8: not in the item context menu, which is the shell's);
  - Backspace / Ctrl+PgUp go to the parent row; on a top-level row they re-root up, with the old root expanded and focused.
- [x] T029 [US3] Reveal vs re-root in `ChangePathToDisk` (`src/fileswn2.cpp`):
  - a target inside the root expands its ancestors and focuses it (no new listing of the root, no history entry);
  - outside the root it changes the path as today (re-root), keeping Tree.
- [x] T030 [US3] Archive and plug-in FS fallback (D2): `TreeWanted` with Detailed; leaving back to disk shows the tree again (`src/fileswn1.cpp`/`fileswn2.cpp`)
- [x] T031 [US3] Info line shows the focused item's relative path (`src/fileswn1.cpp`/status line)

## Phase 6: User Story 4 - The tree keeps up with changes (P2)

**Goal**: changes in the root and expanded folders refresh automatically.
**Independent test**: a file created in an expanded nested folder appears; focus and expansion kept.

- [x] T032 [US4] Snooper: watch the root recursively while the tree has an expanded folder (`src/snooper.cpp` `AddDirectory` / `ChangeDirectory` + a panel flag). Re-register when the expansion becomes empty or non-empty
- [x] T033 [US4] `RefreshDirectory` in Tree (`src/fileswn0.cpp`): re-read keeps expansion (vanished entries dropped), selection, focus and top row by relative path

## Phase 7: User Story 5 - Configure the tree (P3)

**Goal**: the Tree View page, persistence per tab, privacy.
**Independent test**: change the indent → the tree redraws; restart restores; Clear History erases.

- [x] T034 [US5] Add the configuration page `CCfgPageTreeView` (`src/cfgdlg.h`, `src/dialogs4.cpp`, dialog `IDD_CFGPAGE_TREEVIEW` in `src/lang/lang.rc` / `lang.rh`):
  - controls: indent chars (1-12), guides, remember expansion, expand limit, exclusion masks, show excluded;
  - insert it after Views and shift the mode page numbers;
  - remap `LastFocusedPage` with `SalCfgPageIndexFrom453` when the tree values are absent (`src/mainwnd2.cpp`).
- [x] T035 [US5] Add the *Show excluded items* toggle (`CM_TREE_SHOWEXCLUDED`) to the View menu. Apply the exclusion masks in the item builder for nested and top-level rows of a tree
- [x] T036 [US5] Persistence (`src/mainwnd2.cpp`, `src/paneltabs.cpp/.h`):
  - panel and tab `Tree` + `Tree State`, with `View` = 2 while Tree is chosen;
  - the LRU of 10 roots per tab: captured on tab leave, view switch and re-root; restored on tab switch, view switch and start;
  - written only while *Save history* is on; *Clear History* erases memory and registry.
- [x] T037 [US5] Update `PRIVACY.md` in the same change (stored tree roots / expanded folders as history)

## Phase 8: Polish & cross-cutting

- [x] T038 [P] Add new strings in free bundle slots in `src/lang/texts.rc2` / `src/texts.rh2`:
  - the menu items;
  - the page strings;
  - the limit notice;
  - the unreadable tooltip, if any.
- [x] T039 Translations: two-stage `.slt` refresh (stop-rules §2.13), DeepL `--formality prefer_more`, pins in `translations/ui-overrides.json`, `python -m translate.slt --verify`, `build.cmd full`
- [x] T040 [P] Help: a Tree view page and the configuration page in `help/`, linked from the view-modes page
- [x] T041 [P] Add an entry under `## [Unreleased]` in `CHANGELOG.md`
- [x] T042 Write the GUI probe `specs/454-panel-tree-view/probe/tree454_probe.ps1` (quickstart rows R1-R12) and run it on the hidden desktop with a registry backup and restore. Record the results
- [ ] T043 Independent refute-first review (step 7), fix MUST findings, re-review
- [ ] T044 Closing:
  - `closing-report.md`;
  - the `specs/FEATURE-HISTORY.md` entry and its index;
  - person checks appended to the release checklist item;
  - Inbox items for findings of severity ≥ 6.

## Dependencies

- Setup → Foundational (T003-T009) → US1 (T010-T018) → US2 (T019-T027).
- US2 needs rows and names from US1.
- US3 (T028-T031) and US4 (T032-T033) need US1.
- US5 (T034-T037) needs T008 and US1.
- Polish comes last.

## Parallel opportunities

- T003/T004 run alongside T005-T009.
- T038, T040 and T041 can run alongside each other.
- In this single-session run the order is sequential; `[P]` marks independence only.

## Implementation strategy

MVP = US1 (the tree shows and expands). Then US2 (safety) before any probe of commands. US3–US5 follow; then polish, translations, the probe and the review.
