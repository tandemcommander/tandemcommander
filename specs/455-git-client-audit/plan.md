# Implementation Plan: Git Client stabilization — the findings of the seven-reviewer audit

**Branch**: `455-git-client-audit` | **Date**: 2026-12-07 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/455-git-client-audit/spec.md`

## Summary

Fix the 48 defects of the 2026-12-07 audit of the Git Client plug-in (ids S1-S6, D1-D10, T1-T3,
P1-P9, O1-O6, G1-G8, H1-H6) and prove each fixed by a test that fails before and passes after.
Every rule that can be decided without Git or a window moves into the header-only
`src/common/salgit*.h` with saltests (`src/saltests/git455_tests.inc`); the plug-in code calls
them. Behaviour that needs Git or the window is proven by a new hidden-desktop probe
`specs/455-git-client-audit/probe/probe455.ps1` that drives the real plug-in on fixture
repositories (marker programs, user files, two tabs), with a negative control on the plug-in
built from `e71249a0`.

The item's maintainer decisions this plan follows (all binding):

1. Every finding of *Problem* is fixed in this one feature, whatever its severity (not split,
   nothing moved to Inbox).
2. Stabilization only: no new commands or options; only refusal messages and safer defaults a
   fix needs (the new texts are listed in `contracts/strings-455.md`).
3. Every fixed finding has a test that fails before the fix and passes after (saltests for pure
   rules, probe rows for the plug-in's behaviour) - the traceability table in `research.md`
   names the test of each id.

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143; PowerShell 7 probes; Python 3 helpers
**Primary Dependencies**: Win32 API, the plug-in interface 111 (unchanged), `git.exe` >= 2.41
(system Git for Windows), Git LFS optional
**Storage**: the plug-in's registry values (through the plug-in interface) and
`%LOCALAPPDATA%\Tandem Commander\Git Client\repos` - formats unchanged except the trust hash
input (hook findings now carry size + time: a changed hash asks once more, by design)
**Testing**: `saltests` (pure rules), `probe455.ps1` on the hidden desktop
(`tools/run_on_hidden_desktop.ps1`), the 449 I1-I4 / 451 / 452 probes and `inventory.py` as
regression
**Target Platform**: Windows 11 x64
**Project Type**: desktop application plug-in (`gitclient.spl`)
**Performance Goals**: a run returns <= 2 s after Git exits (P2); a terminal merge tool is
refused at once (P1); a graph of 10,000 first-parent merges < 10 lanes (O2)
**Constraints**: plug-in ABI unchanged (no interface change: `SetWindowClosesUnattended`
exists since 107); no new network communication; UTF-8 / WTF-8 text rules; never cut a path
**Scale/Scope**: ~20 files of `src/plugins/gitclient`, 5 headers of `src/common`, ~25 new
strings (refusals) in `lang/lang.rc2` with the two-stage `.slt` refresh

## Constitution Check

| Principle | Check |
|---|---|
| I Build reproducibility | No new dependency; saltests and probes run from the repository. PASS |
| II Backward compatibility (baseline 0.1.0) | Plug-in ABI untouched; stored settings readable as before; the trust hash input changes for repositories with hooks (one more question - a security fix, recorded). PASS |
| III Incremental modernization | Fixes inside the existing structure; pure rules moved to headers. PASS |
| IV Windows commitment | Win32 only. PASS |
| V Plug-in architecture preservation | Only plug-in code and its pure headers; the core is not changed. PASS |
| VI UI consistency | New texts are refusals in the existing form style; Light / Dark unchanged. PASS |

Re-check after design: PASS (no interface, no new option, no new network use).

## Project Structure

### Documentation (this feature)

```text
specs/455-git-client-audit/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md, tasks.md, fix-log.md
├── contracts/
│   ├── git-invocation-455.md   # changes to 449's git-invocation contract
│   └── strings-455.md          # the new / changed UI texts
├── evidence/                   # the seven review reports (copied at closing)
└── probe/
    ├── probe455.ps1            # the end-to-end probe (rows per finding id)
    └── result_*.txt            # before / after
```

### Source Code (repository root)

```text
src/common/
├── salgitrules.h      # S2 keys, S3 read guard, S4 hook values, D3 reset losses, D9 undo gate,
│                      # G7 refspec reverse map, P1 terminal tools, H3 temp names, H5 recent list,
│                      # H1 panel top, T3 selection by key, the global options (O3, O6)
├── salgitparse.h      # O1 message filter, O5 NUL log / stash format, S5 redaction,
│                      # G1 sequencer todo, S1 gitlinks of ls-files -s -z
├── salgitpatch.h      # D4 / D8 partial refusals, O4 combined diff
├── salgitgraph.h      # O2 first parent / no lines / lane cap
└── salgitprogress.h   # G2 / G3 pull arguments
src/plugins/gitclient/ # gcprocess, gcgit, gcops, gccommands, gcframe, gcdiffwnd, gcdialogs,
                       # gcconfig, gitclient, gcwidgets, gcdarkmenu, lang/lang.rc2
src/saltests/git455_tests.inc (+ include in saltests.cpp)
translations/*/gitclient.slt, .origin (the refresh)
```

**Structure Decision**: the existing plug-in layout; one new saltests include, one new probe.

## Phases

- **Phase 0** (`research.md`): one decision per finding id (what, why, alternatives) and the
  test that proves it.
- **Phase 1** (`data-model.md`, `contracts/`, `quickstart.md`): the changed entities (job
  target, finding value, journal gate), the changed Git invocation, the new texts, how to run
  the proof.
- **Order of work** (tasks): S1-S3 (security) and T1 first, then D, P, O, G, H; pure rules with
  their saltests before the plug-in code that calls them; the probe rows written before the fix
  and run on the old plug-in (negative control) and on the new one.

## Complexity Tracking

No constitution violations.
