# Implementation Plan: Git Client trust scan sees hooks named in any letter case

**Branch**: `483-git-hook-name-case` | **Date**: 2026-12-14 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/483-git-hook-name-case/spec.md`

## Summary

`SalGitIsHookFile` (`src/common/salgitrules.h`) compares the hooks-folder name case-sensitively with
Git's lower-case hook names, and the `.sample` test is case-sensitive too. Git for Windows runs
`Post-Checkout` (measured), so the trust scan misses it and the repository opens trusted. The fix
folds the name with the existing ASCII-only `SalGitLower` before both tests; the finding keeps the
on-disk name (callers pass the name unchanged). The rider adds `merge.guitool`, `diff.guitool` and
`mergetool.guidefault` to the exact program-key list of `SalGitIsProgramKey`.

Maintainer decisions followed: none (the item has no `## Decisions`). Choices of the run are in the
spec's *Clarifications* (hook names only, not every file; the three rider keys).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: none new; header-only rules in `src/common/salgitrules.h` (shared by the
Git Client plug-in and `saltests`)
**Storage**: none changed (the stored trust value is a hash of the findings; it changes only for
repositories with a mixed-case hook or one of the three keys - they get the question again, intended)
**Testing**: `saltests` (new `src/saltests/git483_tests.inc`), a hidden-desktop GUI probe
`specs/483-git-hook-name-case/probe/probe483.ps1` on the 455 probe library
**Target Platform**: Windows 11 x64
**Project Type**: desktop application plug-in (Git Client, `gitclient.spl`)
**Performance Goals**: n/a (one string copy per hooks-folder file)
**Constraints**: plug-in ABI untouched; no new UI text; ASCII folding only
**Scale/Scope**: two functions of one header, one test file, one probe

## Constitution Check

| Principle | Check | Result |
|---|---|---|
| I. Build Reproducibility | no new dependency, no build change except the new `.inc` included by `saltests.cpp` | PASS |
| II. Backward Compatibility | lower-case hooks, sample files and every other key keep their findings; the finding format is unchanged | PASS |
| III. Incremental Modernization | a minimal fix in the existing rule | PASS |
| IV. Windows Platform Commitment | follows NTFS case-insensitivity as Git for Windows does | PASS |
| V. Plugin Architecture Preservation | no plug-in API change (`spl_*.h` untouched) | PASS |
| VI. UI Consistency | no new text or dialog; the existing finding texts show the hook and keys | PASS |

Post-design re-check: unchanged, PASS.

## Project Structure

### Documentation (this feature)

```text
specs/483-git-hook-name-case/
├── spec.md
├── plan.md
├── research.md
├── data-model.md
├── quickstart.md
├── contracts/hook-name-rule.md
├── checklists/requirements.md
├── tasks.md
├── fix-log.md
└── probe/probe483.ps1
```

### Source Code (repository root)

```text
src/common/salgitrules.h          SalGitIsHookFile (fold), SalGitIsProgramKey (three keys)
src/saltests/git483_tests.inc     new: the rule's checks
src/saltests/saltests.cpp         #include + call of the new test
```

**Structure Decision**: the rule stays in the shared header (CLAUDE.md: pure decisions in a header
under `src/common/` with `saltests` checks); no plug-in source changes - `GcListHooks` already passes
the on-disk name and `GcFindingTextAt` already shows it.

## Complexity Tracking

None.
