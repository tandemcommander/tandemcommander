# Implementation Plan: Tree view mode in the panel (Alt+1)

**Branch**: `454-panel-tree-view` | **Date**: 2026-12-05 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/454-panel-tree-view/spec.md`. It was clarified with 20
maintainer answers (session 2026-12-05). This plan was written in the maintainer's autonomous run
("finish the whole implementation through the Spec Kit flow, follow the tandem-backlog-implement
rules").

## Summary

View template 0 has been reserved for a tree since Servant Salamander. This feature makes it
**Tree**: Alt+1 shows the disk folder of the panel as an IDE-like tree. The panel path is the
root. Folders expand lazily in place, with chevrons, indent guides and an indent of N average
characters (default 4). Everything else keeps the commander's meaning.

The mechanism (research.md §8, decision D1) is **root-relative names in the panel's own
arrays**:

- Every loaded row is a normal `CFileData` in `Dirs` / `Files`. Its `Name` is the path relative to
  the root (`src\app\main.cpp`). So every existing "panel path + name" site reaches exactly the
  item shown (FR-030, SC-003 by construction).
- A display permutation (`row <-> item`) puts the rows in tree order; it is used only at the list
  box boundary.
- The few sites that need a *single component* get it from one helper:
  - drawing, the extension, sorting siblings;
  - rename and quick rename, the copy/move target name;
  - the shell context menu, clipboard and drag-out data object;
  - pack.
- Selection is confined to one folder (FR-032). A command therefore always has one source folder,
  and the helper `TreeScope` gives that folder plus single-component names wherever the engine
  needs "parent + children".
- Pure rules go to `src/common/saltreeview.h` with `saltests`:
  - indent pixels, depth and last component;
  - display order and the target folder;
  - reveal vs re-root, the one-folder test;
  - expansion-state serialisation and the LRU of roots;
  - the configuration page remap.

**Clarified decisions followed** (spec *Clarifications*, session 2026-12-05):
- Selection: one folder only.
- New items: into the focused folder, or the focused file's folder.
- Enter on a folder: expand/collapse.
- Root: not pinned, changes freely.
- Outside the root: the tree re-roots.
- Memory: per tab.
- Directory line: the root; the info line shows the relative path.
- Archive: opens classically.
- Columns: name only.
- Guides: always, stronger at the focus.
- Expander: always chevrons › / ⌄.
- Exclusion: hides nothing by default.
- Privacy: the expansion state counts as history.
- Quick search: loaded rows + ancestors.
- Ctrl+Enter: the relative path.
- Compare: disabled in the tree.
- Recursive keys: Alt+Shift+→ / ←.
- Limit: 5,000 rows.
- Other roots: the last 10 remembered.
- Configuration: a new "Tree View" page.

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143 (VS2022)
**Primary Dependencies**: WinAPI only (GDI drawing, `FindFirstChangeNotificationW` with
`bWatchSubtree`); nothing new vendored
**Storage**: registry under `SalCfgBaseKey()` / `SALAMANDER_ROOT_REG`. New configuration values
are listed in data-model.md §4. Tree state is stored per panel and per tab: a new `Tree` DWORD and
a `Tree State` string. `View` keeps a template that 0.4.0 understands (FR-041).
**Testing**:
- `saltests`: the pure rules of `saltreeview.h`, `SalTabRecordClamp` for view 0, and the page
  remap.
- Hidden-desktop GUI probe `specs/454-panel-tree-view/probe/tree454_probe.ps1`: Alt+1, expand,
  the same-name safety rows, restart restore, Dark pixels.
- `tools/check_encoding.py --strict`, `build.cmd full`.

**Target Platform**: Windows 11+ x64
**Project Type**: desktop application (core; plug-ins untouched)
**Performance Goals**: SC-001: Alt+1 on 5,000 entries < 1 s; expanding a 10,000-entry folder
< 2 s. The display order is rebuilt in O(n log n); a recursive expand stops at the row limit
(5,000 by default), and Esc stops it within 1 s.
**Constraints**:
- Plug-in ABI and `spl_*.h` unchanged (maintainer-owned).
- UTF-8 / WTF-8 names; a path is never cut.
- Rule 244 (quick-search views) holds on every expand, collapse and refresh.
- Rule 407 (painted pixels are checked).
- Rule 416 (Classic icons not restyled; the chevrons are drawn, not icons).
- 0.4.0 must open the new configuration.

**Scale/Scope**:
- New: one header (`saltreeview.h`) and one core file (`fileswnt.cpp`, the tree's panel methods).
- About 25 core files touched.
- One new configuration page (dialog + class), about 30 new strings.
- Translations of `salamand` (8 languages), help pages, `PRIVACY.md`, `CHANGELOG.md`.

## Constitution Check

| Principle | Status |
|---|---|
| I. Build reproducibility | PASS - no new dependency, `build.cmd` unchanged |
| II. Backward compatibility | PASS - nothing changes until the user presses Alt+1. A 0.4.0 configuration opens unchanged: absent values = defaults, the tree is off. 0.4.0 opens the new configuration: `View` stays a template it knows, and `Tree` / `Tree State` are ignored. A page index remembered by 0.4.0 is mapped (FR-041) |
| III. Incremental modernization | PASS - the reserved slot gets its feature; the Detailed layout is reused, no new layout enum |
| IV. Windows commitment | PASS - WinAPI only |
| V. Plug-in architecture | PASS - no interface change (111 stays). A plug-in cannot switch a panel into Tree (FR-004). In Tree, the plug-in getters give only the root's own items (never a nested row), so path + name stays the right file; documented in contracts/tree-view.md C2 |
| VI. UI consistency | PASS - the scheme colours and the panel font are used; both themes; chevrons drawn identically in both icon sets (FR-007); a configuration page in the existing style |

Re-checked after Phase 1 (data model, contract): unchanged.

## Project Structure

### Documentation (this feature)

```text
specs/454-panel-tree-view/
├── spec.md, research.md (+ research/agent-*.md), plan.md, data-model.md, quickstart.md
├── contracts/tree-view.md
├── checklists/requirements.md
├── probe/tree454_probe.ps1, result_*.txt
├── fix-log.md, closing-report.md
└── tasks.md
```

### Source Code (repository root)

```text
src/common/saltreeview.h      NEW  pure rules (header-only): components, depth, indent px,
                                   display order, target folder, reveal/re-root, one-folder test,
                                   state serialisation + LRU, page remap
src/fileswnt.cpp              NEW  CFilesWindow tree methods: state, read expanded folders,
                                   rows, expand/collapse/recursive, re-root/reveal, scope, paint
                                   helpers (indent, chevron, guides)
src/fileswnd.h                     tree members of CFilesWindow (state, rows, helpers)
src/filesbx1.cpp                   row <-> item at the list box boundary (paint, rect, hit, ensure)
src/fileswn0.cpp                   keys (Right/Left/Enter/Backspace/Ctrl+PgUp/PgDn, Alt+Shift),
                                   QF ancestors, RefreshDirectory keeps the tree
src/fileswn1.cpp, fileswn2.cpp     view template 0 guards; Execute on folder = toggle; widths;
                                   ChangePathToDisk reveal / re-root; archive fallback
src/fileswn3.cpp                   ReadDirectory: + expanded folders; item helper shared
src/fileswn4.cpp                   DrawBriefDetailedItem: indent, chevron, guides, last component
src/fileswn5.cpp, fileswn6.cpp,    single-component sites: quick rename, rename, F7, Shift+F4,
fileswn8.cpp, fileswn9.cpp,        copy/move target name, paste/drop folder, selection confined
shellsup.cpp, fileswn7.cpp         shell context menu / clipboard / drag-out / pack via TreeScope
src/snooper.cpp                    recursive watch of the root while the tree shows nested rows
src/mainwnd2.cpp, mainwnd3.cpp     configuration values, panel/tab Tree + Tree State, View menu,
                                   commands (Set as tree root, Show excluded items), Clear History
src/paneltabs.cpp/.h               per-tab tree state (LRU of 10 roots)
src/dialogs4.cpp, cfgdlg.h         CCfgPageTreeView, page list, Views page guards
src/salamdr4.cpp, salamdr1.cpp     template 0 named Tree; plug-in SetViewMode refusal; config
src/common/saltabs.cpp             SalTabRecordClamp keeps view 0
src/lang/lang.rc, lang.rh          IDD_CFGPAGE_TREEVIEW
src/lang/texts.rc2, texts.rh2      strings (re-text IDS_TREE_VIEW*, new ones in free slots)
src/resource.rh2, menu             CM_TREE_SETROOT, CM_TREE_SHOWEXCLUDED
src/saltests/saltests.cpp          TestTreeView454
translations/*/salamand.*          refreshed (stop-rules §2.13); ui-overrides pins if needed
help/                              tree view page + configuration page
PRIVACY.md, CHANGELOG.md           same change
```

**Structure Decision**: the established pattern:
- the pure rules go into a header-only file under `src/common/`, tested by `saltests`;
- the panel behaviour goes into one new `fileswn*.cpp` unit;
- the existing sites get small, commented changes keyed on `IsTreeActive()`.

## Complexity Tracking

None. The display permutation is the minimum that a dirs-first index model needs to show
interleaved rows. Its alternative (research §8, D1) was rejected.
