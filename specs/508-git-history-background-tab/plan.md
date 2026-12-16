# Implementation Plan: Git Client - a tab read in the background shows its History when the user returns to it

**Branch**: `508-git-history-background-tab` | **Date**: 2026-12-16 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/508-git-history-background-tab/spec.md` (backlog item
`git-client-tab-loaded-in-background-shows-empty-history`)

## Summary

A tab's read (`CGcFrame::Refresh`) that ends while another tab is active returns before its history
load, and `ActivateTab` reloads only a tab that is `Stale` or not `Loaded` - so the tab keeps an empty
History until F5. Now the completion keeps the history load the read asked for as the tab's
`HistoryWanted`, and the activation loads it (directly, or by the read it starts anyway). The same
switch also clears the changed-files header, and - a finding of the measurement (severity 3) - clears
the history filter fields with the filters `ActivateTab` already clears, reloading a tab whose list was
loaded with a filter. The decisions are two pure rules in `src/common/salgitpage.h` with saltests.

Maintainer decisions followed: none (the item has none). The item's Approach is followed in its first
form (load on activation, not a `git log` for every background tab).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: WinAPI; the system's `git.exe` (unchanged use)
**Storage**: N/A (nothing stored; `HistoryWanted` lives in memory with the tab)
**Testing**: `saltests` (`SalGitHistoryOnRead`, `SalGitActivateHistory` in `src/common/salgitpage.h`,
new `src/saltests/git508_tests.inc`); GUI probe `specs/508-git-history-background-tab/probe/probe508.ps1`
(hidden desktop, the 455 slow-git wrapper as the timing seam)
**Target Platform**: Windows 11 x64
**Project Type**: desktop application plug-in (Git Client, `src/plugins/gitclient`)
**Performance Goals**: no extra Git process for a tab nobody looks at; one `git log` on the activation
of a tab whose load was skipped (what F5 did by hand)
**Constraints**: no new UI string, setting, stored value or seam in the product
**Scale/Scope**: `gcframe.h`, `gcframe.cpp`, one common header, one saltests file

## Constitution Check

| Principle | Check |
|---|---|
| I Build reproducibility | no new dependency, no project change except the saltests include - PASS |
| II Backward compatibility | a loaded tab that wants nothing is not read again on activation (as before); nothing stored - PASS |
| III Incremental modernization | a local fix, pure rules in a header with saltests - PASS |
| IV Windows commitment | WinAPI only - PASS |
| V Plug-in architecture | no `spl_*.h` change, `LAST_VERSION_OF_SALAMANDER` unchanged - PASS |
| VI UI consistency | no new text; the filter fields now show the filter that is in force - PASS |

Public claims: no network or storage change; `PRIVACY.md` unaffected. Post-design re-check: PASS.

## Project Structure

### Documentation (this feature)

```text
specs/508-git-history-background-tab/
├── plan.md  research.md  data-model.md  quickstart.md  contracts/history-rules.md
├── fix-log.md  closing-report.md (later)
├── probe/probe508.ps1, result_*.txt, shots_*/
└── tasks.md
```

### Source Code

```text
src/common/salgitpage.h              SalGitHistoryOnRead, SalGitActivateHistory (508)
src/saltests/git508_tests.inc        TestGit508 (+ include and call in saltests.cpp)
src/plugins/gitclient/gcframe.h      CGcTabRepo::HistoryWanted
src/plugins/gitclient/gcframe.cpp    Refresh's completion (keep / load), LoadHistory (clears the wish),
                                     ActivateTab (rule, header, filter fields)
```

**Structure Decision**: existing plug-in layout; the tab rules of the Git Client live in
`salgitpage.h` (452, 462, 463), already included by `gcframe.h`.

## Complexity Tracking

None.
