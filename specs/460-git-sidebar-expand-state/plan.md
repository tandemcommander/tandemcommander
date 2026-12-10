# Implementation Plan: Git Client — the sidebar remembers per repository which groups are expanded

**Branch**: `460-git-sidebar-expand-state` | **Date**: 2026-12-10 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/460-git-sidebar-expand-state/spec.md`

**Note**: this plan was written after the implementation in the same session (the maintainer
asked to analyse, design and implement in one go); it records the design that was built and
verified (`fix-log.md`), not a forecast.

## Summary

The Git Client's sidebar (plug-in `gitclient`) keeps the folds of its groups — the sections
WORKSPACE, BRANCHES, TAGS, REMOTES, STASHES, every branch folder and every remote — per
repository and restores them when the repository opens again; a repository without a
remembered state opens with WORKSPACE and BRANCHES expanded, TAGS, REMOTES and STASHES
collapsed (maintainer decisions of 2026-12-10, spec *Clarifications*).

Approach: the tab already held the folds as a set of collapsed group keys
(`CGcTabRepo::SidebarCollapsed`); the set is now encoded into a new per-repository setting
`CGcRepoSettings::Sidebar` (stored with the recent-repository entry, registry value
`Recent\<n>\Sidebar`), decoded in `GcAddRepoTab` (the one place a tab is made), and written at
every toggle through a new `GcRepoSetSidebar` that updates the entry in place. Pure rules
(defaults, key validity, encode / decode, prune of groups that are gone, "may this click fold")
live in the header-only `src/common/salgitsidebar.h` with saltests. A click or Left / Right that
could not show its effect (filter holds text, empty section) no longer changes a fold.

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143, pure WinAPI
**Primary Dependencies**: none new (plug-in `gitclient`, new shared header `src/common/salgitsidebar.h`)
**Storage**: the plug-in's configuration through the core's registry interface — one new
`REG_BINARY` value `Sidebar` (UTF-8) in each `Recent\<n>` key; no new key, no file
**Testing**: `saltests` (`src/saltests/git460_tests.inc`), GUI probe
`specs/460-git-sidebar-expand-state/probe/probe460.ps1` on the hidden desktop; regression
probes 452 and 459
**Target Platform**: Windows 11 x64
**Project Type**: desktop application plug-in
**Performance Goals**: no measurable cost — a toggle encodes at most 256 short keys; a tab's
opening decodes them once
**Constraints**: plug-in ABI untouched; no UI string added or removed (no `.slt` refresh);
`PRIVACY.md` updated in the same change (branch-folder and remote names are now stored)
**Scale/Scope**: 6 files of `src/plugins/gitclient/`, one new shared header, one test file

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

- I Build reproducibility: no new dependency; a header-only rule file; build unchanged — PASS
- II Backward compatibility: the default folds change (REMOTES now collapsed). The Git Client
  (449) is not in any published release yet (0.4.0 is the last published; 0.5.0 is prepared, not
  released), so no released behaviour regresses; the change is the maintainer's explicit
  decision. The configuration stays readable both ways: an older plug-in ignores `Sidebar`, a
  stored `Recent` without it means "the defaults"; `GC_CONFIG_VERSION` unchanged — PASS
- III Incremental modernization: an existing in-memory structure persisted; no rewrite — PASS
- IV Windows commitment: pure WinAPI, registry through the core's interface — PASS
- V Plugin architecture preservation: inside one plug-in; `LAST_VERSION_OF_SALAMANDER` untouched — PASS
- VI UI consistency: no new control or dialog; the sidebar draws as before — PASS
- Standing rules (CLAUDE.md): names stored as UTF-8 bytes (`GcSetU8`, never an `A` API or
  `CP_ACP`); the setting obeys *Save history* like the rest of `Recent`; `PRIVACY.md` updated in
  the same change — PASS

**Post-design re-check**: unchanged — PASS (the review's MUST-1 tightened `GcRepoTouch` so that a
stale copy never moves the stored state back; no principle affected).

## Project Structure

### Documentation (this feature)

```text
specs/460-git-sidebar-expand-state/
├── spec.md              # the specification (with the maintainer's decisions)
├── plan.md              # this file
├── research.md          # Phase 0: measured current behaviour, decisions
├── data-model.md        # Phase 1: the fold state, its keys and lifecycle
├── quickstart.md        # Phase 1: how to validate
├── contracts/
│   └── sidebar-state.md # the stored form and the rules of salgitsidebar.h
├── checklists/requirements.md
├── fix-log.md           # running log, verification, review
└── probe/               # probe460.ps1, results, regression logs, shots
```

### Source Code (repository root)

```text
src/common/
└── salgitsidebar.h          # NEW: pure rules (defaults, encode/decode, prune, can-toggle)
src/plugins/gitclient/
├── gcconfig.h / gcconfig.cpp   # CGcRepoSettings::Sidebar, load/save, GcRepoSetSidebar,
│                               # GcRepoTouch keeps a stored Sidebar
├── gcframe.h                   # SidebarCollapsed default, RefsOk, CGcSidebar::Filtering
├── gcframe.cpp                 # RefsOk from the refresh, probe props removed at destroy
├── gcdialogs.cpp               # GcAddRepoTab decodes the stored state
└── gcviews.cpp                 # toggle stores + prunes; click/key guard; probe seam
src/saltests/
├── git460_tests.inc            # NEW: saltests of salgitsidebar.h
└── saltests.cpp                # includes and runs them
PRIVACY.md                      # Git Client: the sidebar state named
specs/449-git-client-plugin/contracts/gitclient-storage.md   # Recent\<n>\Sidebar
```

**Structure Decision**: the existing plug-in and shared-rule layout (as features 452 / 459:
`salgitpage.h` + `git452_tests.inc`); no new project.

## Complexity Tracking

No constitution violations to justify.
