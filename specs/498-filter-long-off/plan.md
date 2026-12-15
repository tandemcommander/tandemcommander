# Implementation Plan: Change Filter takes a panel filter as long as the panel holds it

**Branch**: `498-filter-long-off` | **Date**: 2026-12-15 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/498-filter-long-off/spec.md`

## Summary

Change Filter refuses every OK while the panel's filter is longer than 259 bytes, because its field
is measured against `MAX_PATH` first (feature 270) - also with "Do not use filter". The panel's
filter group holds `MAX_GROUPMASK` (1001 with the zero); so does a tab record. The fix moves every
limit of the dialog to the group's capacity: the byte check in `Validate`, the check group's
`EditLine`, the read in `Transfer`, and the combo's typing limit. Two consumers measured as unable
to take a longer filter are fixed with it: the panel's own `Filter` value read at start into
`char[MAX_PATH]` (`mainwnd2.cpp`: error box + filter lost after a restart) and the directory line
that copies the filter into `MAX_PATH` bytes (`fileswn1.cpp`: shown cut, possibly inside a
character - a finding of severity 3, fixed on the way). The filter history already allocates by
length.

Maintainer decisions followed: none (the item has no `## Decisions`).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: WinAPI only (no new dependency)
**Storage**: registry values `Left Panel\Filter` / `Right Panel\Filter` and `...\Tabs\<n>\Filter`
(unchanged layout; only longer values are now read whole), history key `Filter History`
**Testing**: hidden-desktop probe `probe/fltlong_probe.ps1` (8 rows), feature 392's probe and 270's
filter rows as regression; `saltests` (unchanged rules, run as the standard check)
**Target Platform**: Windows 11 x64
**Project Type**: desktop application (core `salamand` module)
**Performance Goals**: n/a
**Constraints**: never cut a name or a mask text (CLAUDE.md *Text and names*); UTF-8 throughout;
no UI string change
**Scale/Scope**: three source files of the core

## Constitution Check

| Principle | Check |
|---|---|
| I. Build reproducibility | no new dependency, no build change |
| II. Backward compatibility | same registry values and history; a filter up to 259 bytes behaves as before; a stored value over 1000 bytes is still not read (as before for over 259) |
| III. Incremental modernization | limits moved at the existing sites |
| IV. Windows commitment | WinAPI only |
| V. Plug-in architecture | `MAX_GROUPMASK` is the existing public constant; `GetFilterFromPanel` already uses it; no `spl_*.h` change, interface 111 unchanged |
| VI. UI consistency | no new UI, no new string; the existing "too long" message stays for a text over the capacity |

Gate: PASS (pre-design and post-design).

## Project Structure

### Documentation (this feature)

```text
specs/498-filter-long-off/
├── spec.md
├── plan.md
├── research.md
├── data-model.md
├── quickstart.md
├── fix-log.md
├── probe/fltlong_probe.ps1, result_*.txt
└── tasks.md
```

No `contracts/`: nothing a plug-in or another program relies on changes.

### Source Code (repository root)

```text
src/dialogs3.cpp     CFilterDialog::Validate / Transfer - limits MAX_PATH -> MAX_GROUPMASK
src/mainwnd2.cpp     LoadPanelConfig: the panel's Filter value read into MAX_GROUPMASK; the
                     ConfigVersion < 22 conversion bounded
src/fileswn1.cpp     DirectoryLineSetText: the buffer sized for the whole filter
```

**Structure Decision**: fix at the existing sites; no new header - the only rule is "the capacity
is `MAX_GROUPMASK`", already a constant shared with tab records (static_assert in `paneltabs.h`).
The pure-decision rule (stop-rules §2.5) has nothing to put in a header; the probe proves the
behaviour.

## Complexity Tracking

None.
