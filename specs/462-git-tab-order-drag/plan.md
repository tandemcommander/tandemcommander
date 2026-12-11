# Implementation Plan: Git Client — tabs restored in order, *New Tab* always last, drag and drop

**Branch**: `462-git-tab-order-drag` | **Date**: 2026-12-11 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/462-git-tab-order-drag/spec.md`

## Summary

Three changes of the Git Client window's tab strip (plug-in `gitclient`):

1. **The *New Tab* page is always the strip's last item.** The page's position (`Page.Pos`, 452)
   is no longer a stored place: it is always `Tabs.size()`. Every new repository tab is inserted
   before it; a repository replacing the page lands at the end. The page cannot be dragged and
   nothing is dropped after it.
2. **The last session's tabs come back in their saved order, the saved active tab active.** Each
   restored tab carries its *rank* (index in the saved list); a new tab is inserted by the pure
   rule `SalGitRestoreInsertAt` (before the first tab with a higher rank or without a rank), so
   lookups ending in any order give the saved order. The saved list records the active tab too
   (`OpenTabsActive`); when the window opens without a route of its own (no panel folder), the
   start page stays until the saved active tab is restored and is then replaced by it - one
   activation, no flicker; if it cannot be restored, the leftmost restored tab.
3. **Drag and drop + keys.** `CGcTabs` captures the mouse on a repository tab, starts a drag after
   the system's drag distance, shows the landing place by moving the other tabs aside (pure rule
   `SalGitDragSlot`, stable near borders), and posts `WM_GC_TABMOVE` on release; the frame's
   `MoveTab` reorders `Tabs`, activates the moved tab and saves. Esc, a lost capture, or a change
   of the tab set cancels. Ctrl+Shift+PgUp / PgDn (`CM_MOVETABLEFT` / `CM_MOVETABRIGHT`) and two
   items of the repository tab's context menu move the active tab by one.

Measure first (rule *Working method*): a probe on the build before the change records the page's
place after a restore for a folder outside a repository and the order with a slow first lookup
(expected FAIL), and the restore after a window close and after a program restart (expected PASS:
the maintainer's "it should already work" is verified, not assumed).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143, pure WinAPI
**Primary Dependencies**: none new (plug-in `gitclient`, shared header `src/common/salgitpage.h`)
**Storage**: the plug-in's registry values `OpenTabs` (unchanged format: UTF-8 top levels joined
by `\n`, now in the strip's order) and new `OpenTabsActive` (DWORD, index into `OpenTabs`; absent
= the first). Both follow *Save history*, both removed by *Clear History*.
**Testing**: `saltests` (`src/saltests/git452_tests.inc` extended with 462 checks), GUI probe
`specs/462-git-tab-order-drag/probe/probe462.ps1` on the hidden desktop (slow-git wrapper of 455
for the lookup order), regression probes 452, 459, 460
**Target Platform**: Windows 11 x64
**Project Type**: desktop application plug-in
**Performance Goals**: a drag repaints the strip only when the landing slot changes
**Constraints**: plug-in ABI untouched; two new UI strings → two-stage `.slt` refresh of module
`gitclient`; `PRIVACY.md` names the stored order / active tab (same change)
**Scale/Scope**: ~10 functions in 6 files of `src/plugins/gitclient/`, one shared header

## Constitution Check

- I Build reproducibility: no new dependency — PASS
- II Backward compatibility: `OpenTabs` keeps its format; `OpenTabsActive` is a new optional value
  an older build ignores; no plug-in interface change — PASS
- III Incremental modernization: the 452 / 459 rules extended, not replaced — PASS
- IV Windows commitment: pure WinAPI (`SetCapture`, `SM_CXDRAG`) — PASS
- V Plugin architecture preservation: inside one plug-in; `LAST_VERSION_OF_SALAMANDER` untouched — PASS
- VI UI consistency: the drag uses the strip's own paint in Light / Dark / High Contrast; the keys
  follow the browsers' convention (Ctrl+Shift+PgUp / PgDn); menu items show their shortcuts — PASS

Post-design re-check: unchanged — PASS.

## Project Structure

### Documentation (this feature)

```text
specs/462-git-tab-order-drag/
├── spec.md  plan.md  research.md  data-model.md  quickstart.md
├── contracts/tab-strip.md
├── checklists/requirements.md
├── fix-log.md
├── probe/probe462.ps1 (+ results, shots)
└── tasks.md
```

### Source Code (repository root)

```text
src/common/salgitpage.h                 SalGitRestoreInsertAt, SalGitRestorePlace, SalGitDragSlot,
                                        SalGitTabMoveTarget (+ the page-last note)
src/saltests/git452_tests.inc           462 checks (incl. negative controls of the old placement)
src/plugins/gitclient/gcframe.h/.cpp    PagePos() = Tabs.size(); CreateFrame (session order, wanted
                                        active); OpenPathDone (restore end -> fallback); SaveOpenTabs
                                        (strip order, pending by rank, active); MoveTab; WM_GC_TABMOVE;
                                        UpdateTabs (strip text); tab context menu items
src/plugins/gitclient/gcdialogs.cpp     GcAddRepoTab: rank, insertion index, SalGitRestorePlace
src/plugins/gitclient/gcwidgets.h/.cpp  CGcTabs: press / drag / cancel, visual order in Relayout,
                                        GC_TABS_ITEMRECT seam, window text
src/plugins/gitclient/gccmds.h          CM_MOVETABLEFT, CM_MOVETABRIGHT (appended)
src/plugins/gitclient/gccommands.cpp    the two commands; CM_ESCAPE cancels a drag first
src/plugins/gitclient/gcchrome.cpp      CmdEnabled of the two commands
src/plugins/gitclient/gcconfig.h/.cpp   OpenTabsActive load / save / delete
src/plugins/gitclient/gitclient.cpp     ClearHistory resets OpenTabsActive
src/plugins/gitclient/gitclient.rh2, lang/lang.rc2   IDS_M_MOVETABLEFT 1008, IDS_M_MOVETABRIGHT 1009
specs/452-git-client-new-tab-panel/probe/inventory.py  PgUp / PgDn in shown shortcuts (if needed)
translations/*/gitclient.slt, .origin   refreshed
PRIVACY.md                              the stored tab order and active tab
```

**Structure Decision**: existing files only; pure rules in `salgitpage.h` beside the 452 / 459
page rules (`contracts/tab-strip.md` extends 452's `page-rules.md`).

## Complexity Tracking

None.
