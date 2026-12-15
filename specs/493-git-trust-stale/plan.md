# Implementation Plan: The Git Client's trust decision follows a configuration changed in an open tab

**Branch**: `493-git-trust-stale` | **Date**: 2026-12-15 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/493-git-trust-stale/spec.md`

## Summary

Every repository tab of the Git Client gets one shared trust state (`CGcTrustLive`, extended from
feature 455's include-only object) that every copy of the tab's context and every `CGcRun` built
from it points to. `GcRun` - the one entry of every Git process of a tab - first compares the
state's stamp (configuration files digested, hooks folders and `.git/modules` folders listed) with
the disk; on a difference the whole trust scan (`GcTrustScan`) runs again, under the state's scan
lock, and the pure rule `SalGitTrustRescanned` (new, `salgitrules.h`) decides the new state: a
trusted tab whose findings differ from the trusted value drops to Open Safely, an untrusted tab
adds the new keys to what is switched off. The run then takes the state's current decision
(untrusted switches, the keys switched off). Tabs with includes keep 455's full rescan at batch
starts (`GcTrustRecheck`), now for trusted tabs too - after reviews 1 and 2 only those whose
includes the stamp cannot follow (`Watch.Full`, spec FR-003 as amended); the others have the
included files and, for `onbranch:`, HEAD in the stamp. A change of state posts a message to the Git
window, which copies the state into the tab (band, *Trust*). *Trust* lists the state's current
findings and trusts through `SalGitTrustAccept`: the shown set's value is stored, the tab becomes
trusted only if that set is still the current one.

Maintainer decisions followed: none (the item has none).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143  
**Primary Dependencies**: WinAPI (FindFirstFileW, GetFileAttributesExW, BCrypt SHA-256); the plug-in's own Git runner  
**Storage**: none new (the stored trust value per repository is unchanged)  
**Testing**: `saltests` (pure rule), GUI probe `probe/probe493.ps1` on the hidden desktop, regression probes 483 and 455 rows of trust  
**Target Platform**: Windows 11 x64  
**Project Type**: desktop application plug-in (`gitclient.spl`)  
**Performance Goals**: the stamp check costs well under 1 ms per Git run for a repository without submodules (a few file opens and one folder listing); SC-004 measured on a repository with submodules  
**Constraints**: no new UI string, no plug-in API change, no change of stored data  
**Scale/Scope**: `gcgit.h/.cpp`, `gcprocess.h/.cpp`, `gcframe.h/.cpp`, `gcdialogs.cpp`, `gccommands.cpp`, `gcops.cpp`, `gcsignin.cpp`, `src/common/salgitrules.h`, `src/common/tests` (saltests)

## Constitution Check

| Principle | Check |
|---|---|
| I Build reproducibility | no new dependency (BCrypt is a Windows library the plug-in links already) - PASS |
| II Backward compatibility | stored trust values unchanged; unchanged repositories run the same command lines (FR-010) - PASS |
| III Incremental modernization | extends the 455 object instead of a new mechanism - PASS |
| IV Windows commitment | WinAPI only - PASS |
| V Plugin architecture | inside one plug-in, no `spl_*.h` change - PASS |
| VI UI consistency | existing band, button and question reused, no string - PASS |

Post-design re-check: PASS (no change).

## Project Structure

### Documentation (this feature)

```text
specs/493-git-trust-stale/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md, tasks.md
├── contracts/trust-state.md   # the internal contract of the shared trust state
├── fix-log.md
└── probe/probe493.ps1, result_*.txt
```

### Source Code

```text
src/common/salgitrules.h                   # CSalGitTrustState, SalGitTrustRescanned, SalGitTrustAccept
src/common/tests/                          # saltests checks of the two rules (TestGitTrustState493)
src/plugins/gitclient/gcgit.h / gcgit.cpp  # CGcTrustLive (state + stamp + scan lock), GcTrustScan watch list,
                                           # GcTrustStamp, GcTrustCheckRun, GcTrustRecheck for every tab
src/plugins/gitclient/gcprocess.h / .cpp   # CGcRun::Trust; GcRun checks first
src/plugins/gitclient/gcframe.h / .cpp     # the tab's state copied from the shared one (WM_GC_TRUSTCHANGED), TcGit.Untrusted
src/plugins/gitclient/gcdialogs.cpp        # GcAddRepoTab: the state for every tab, its first stamp
src/plugins/gitclient/gccommands.cpp       # CM_B_TRUST: current findings, SalGitTrustAccept
src/plugins/gitclient/gcops.cpp, gcsignin.cpp # ctx.IsUntrusted() where ctx.Untrusted was read
```

**Structure Decision**: all inside the Git Client plug-in plus one pure rule in the shared header.

## Complexity Tracking

No constitution violation.
