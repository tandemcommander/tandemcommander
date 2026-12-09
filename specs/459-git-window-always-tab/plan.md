# Implementation Plan: Git Client — the window always has a tab

**Branch**: `459-git-window-always-tab` | **Date**: 2026-12-09 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/459-git-window-always-tab/spec.md`

## Summary

The Git Client window (plug-in `gitclient`) loses its tab-less "empty window": with no repository
tab the *New Tab* page is always shown; the page closed as the only tab closes the window; "+" is
off while the page is active and always shows the page without a folder line. Follows every
maintainer decision of the item (spec *Maintainer decisions*, all binding):

1. no empty window — the page at the start, after the last tab closes, outside a repository;
2. the lone page's close (Esc, x, Ctrl+W, tab menu, middle click) closes the window;
3. the last repository tab's close shows the page;
4. one page; "+" / *File > New Tab* / Ctrl+T off with the tooltip "A New Tab is already open"
   while it is active, otherwise activating it;
5. "+" shows the page without the folder line.

Approach: the page is created by `CreateFrame` before any request runs, so it is the window's
state while a repository is found; the placement rule `SalGitPagePlace` learns that a page which
is the only tab is the window's empty state (any route's repository takes its place; a restore
only when the page has no folder); `ClosePage` posts `WM_CLOSE` instead of showing the empty
window; `CloseTab` shows the page; `CmdEnabled(CM_NEWTAB)` and the strip's "+" follow
`!PageActive()`; `CM_NEWTAB` passes an empty folder. A finding of the measurement (a close during
the start's restore saves only the tabs restored so far, more reachable now that one Esc closes
the window) is fixed: the restores still under way stay in the saved list (spec FR-008).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143, pure WinAPI
**Primary Dependencies**: none new (plug-in `gitclient`, shared header `src/common/salgitpage.h`)
**Storage**: the plug-in's `OpenTabs` value (unchanged format: UTF-8 top levels joined by `\n`)
**Testing**: `saltests` (`src/saltests/git452_tests.inc` extended), GUI probe
`specs/459-git-window-always-tab/probe/probe459.ps1` on the hidden desktop, probe 452 updated
**Target Platform**: Windows 11 x64
**Project Type**: desktop application plug-in
**Performance Goals**: n/a (no new work on any path)
**Constraints**: plug-in ABI untouched; UI strings changed → two-stage `.slt` refresh of module
`gitclient` (one string added, two removed)
**Scale/Scope**: ~6 functions in 5 files of `src/plugins/gitclient/`, one shared header

## Constitution Check

- I Build reproducibility: no new dependency, build unchanged — PASS
- II Backward compatibility: no plug-in interface, registry layout or file format change; the
  saved open tabs keep their format — PASS
- III Incremental modernization: a behaviour change of one window, the 452 rules extended — PASS
- IV Windows commitment: pure WinAPI — PASS
- V Plugin architecture preservation: inside one plug-in; `LAST_VERSION_OF_SALAMANDER` untouched — PASS
- VI UI consistency: the page looks the same everywhere; "+" off drawn like the window's other
  disabled buttons (`GcDrawIcon(..., disabled)`) in both themes — PASS

## Project Structure

### Documentation (this feature)

```text
specs/459-git-window-always-tab/
├── plan.md  research.md  data-model.md  quickstart.md
├── contracts/window-tabs.md
├── checklists/requirements.md
├── fix-log.md
├── probe/probe459.ps1
└── tasks.md
```

### Source Code (repository root)

```text
src/common/salgitpage.h                     SalGitPagePlace (+ tabs, pageHasFolder), SalGitNewTabOn
src/saltests/git452_tests.inc               checks of the new rules
src/plugins/gitclient/gcframe.cpp/.h        CreateFrame, ClosePage, CloseTab, UpdateTabs, OpenPathDone,
                                            SaveOpenTabs, PendingRestores
src/plugins/gitclient/gccommands.cpp        CM_NEWTAB (no folder)
src/plugins/gitclient/gcchrome.cpp          CmdEnabled(CM_NEWTAB), the start panel's heading / hint
src/plugins/gitclient/gcdialogs.cpp         GcAddRepoTab / GcActivateOpenTab: the new arguments
src/plugins/gitclient/gcwidgets.cpp/.h      CGcTabs::PlusOff (paint, hit, tooltip)
src/plugins/gitclient/gitclient.rh2, lang/lang.rc2   IDS_L_TAB_NEW_OPEN (2411) added;
                                            IDS_L_WELCOME (2421), IDS_L_WELCOMEHINT (2422) removed
specs/452-git-client-new-tab-panel/probe/   probe452.ps1 and inventory.py follow the new rules
translations/*/gitclient.slt, .origin       refreshed
```

**Structure Decision**: existing files only; the pure rules stay in `salgitpage.h` (the 452
contract `page-rules.md` is the plug-in's own, not a plug-in API contract).
