# Implementation Plan: Git Client shows Git LFS progress printed on standard output

**Branch**: `510-lfs-progress-stdout` | **Date**: 2026-12-17 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/510-lfs-progress-stdout/spec.md`

## Summary

Git LFS prints its progress meter on standard output; the Git Client's progress window takes its
status line (phase, percent, counts) only from standard error, so an LFS download shows the
connecting text for its whole length. The fix: one pure rule in `src/common/salgitprogress.h`,
`SalGitProgressForStatusStream(piece, err)` - standard error as today (Git's exact progress form,
458 round 16); standard output only when the line is in that exact form, has no `remote: ` prefix and
names a Git LFS meter phase (*Downloading / Uploading / Checking out LFS objects*). `CGcOpRun::Output`
(`gcprogress.cpp`) uses it for both streams. A new phase `sgphLfsCheckout` ("Checking out LFS
objects") with the string `IDS_PW_PH_LFSCHECKOUT` *Checking out Git LFS files* (free slot 2196 of an
existing bundle, rule 084), translated by the two-stage `.slt` refresh of module `gitclient`.
Maintainer decisions followed: none (the item has none).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: WinAPI; the Git Client plug-in (`src/plugins/gitclient/`); shared header-only rules `src/common/salgitprogress.h`, `salgitparse.h`
**Storage**: N/A (no stored data changes)
**Testing**: `saltests` (new `src/saltests/git510_tests.inc`); GUI probe `specs/510-lfs-progress-stdout/probe/probe510.ps1` on the hidden desktop with a local LFS remote and a throttling custom transfer agent
**Target Platform**: Windows 11 x64
**Project Type**: desktop application plug-in
**Performance Goals**: the strict check is linear and refuses lines over 256 characters at once (`SalGitLineIsGitProgress`) - classifying every stdout piece adds no measurable cost (a `git log` piece is refused on its first characters or its length)
**Constraints**: the 458 round 16 rule (status only from Git's exact form, no free text) stays; plug-in ABI untouched; no new network communication; Details output unchanged
**Scale/Scope**: 3 source files + 1 header + 1 string + tests + probe

## Constitution Check

| Principle | Check |
|---|---|
| I Build reproducibility | no new dependency; build.cmd unchanged |
| II Backward compatibility | behaviour changes only where the window showed a wrong text; no stored data, no ABI |
| III Incremental modernization | a pure header rule with tests (CLAUDE.md working method) |
| IV Windows commitment | WinAPI only |
| V Plugin architecture | inside one plug-in; `spl_*.h` untouched |
| VI UI consistency | the new phase text follows the existing *... Git LFS files* strings; translated for all enabled languages |

Gate: PASS (no violations). Re-check after design: PASS.

## Project Structure

### Documentation (this feature)

```text
specs/510-lfs-progress-stdout/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md
├── contracts/status-line-rule.md
├── fix-log.md
├── probe/ (probe510.ps1, slow_lfs_agent.py, results)
└── tasks.md
```

### Source Code (repository root)

```text
src/common/salgitprogress.h          # sgphLfsCheckout, SalGitPhaseOf row, SalGitPhaseIsLfs, SalGitProgressForStatusStream
src/plugins/gitclient/gcprogress.cpp # CGcOpRun::Output uses the stream rule; GcPwPhaseText maps the new phase
src/plugins/gitclient/gitclient.rh2  # IDS_PW_PH_LFSCHECKOUT 2196
src/plugins/gitclient/lang/lang.rc2  # its English text
src/saltests/git510_tests.inc        # the rule's checks; included and called from saltests.cpp
translations/*/gitclient.slt|.origin # the refresh
```

**Structure Decision**: the existing plug-in and shared-header layout; no new project.

## Complexity Tracking

None.
