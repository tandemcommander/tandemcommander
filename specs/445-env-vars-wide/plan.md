# Implementation Plan: Environment variables passed to the program keep their exact value

**Branch**: `445-env-vars-wide` | **Date**: 2026-12-01 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/445-env-vars-wide/spec.md`

## Summary

At start (and on every "Environment" refresh) `CEnvVariables` in `src/salamdr7.cpp` snapshots the
process environment with the code-page `GetEnvironmentStrings`, lets the shell regenerate it, and
re-adds the variables the regeneration dropped with the code-page `SetEnvironmentVariable` - so a
launcher-passed name or value outside the ANSI code page is rewritten (`?`, best-fit). The fix moves
the pure part (parse a wide environment block, sort and look up names by the system's rule, find the
variables of the start environment that the regenerated one lacks) into the header-only
`src/common/salenvdiff.h` with `saltests` checks, and makes `CEnvVariables` wide:
`GetEnvironmentStringsW` / `FreeEnvironmentStringsW` / `SetEnvironmentVariableW`, names compared with
`CompareStringOrdinal(..., TRUE)`. The binary search that missed its last candidate
(`FindItemIndex`, `while (left < right)`) is replaced by a correct one (finding on the way, severity
<= 5). Behaviour otherwise unchanged: the same set is re-added, nothing deleted, the regenerated value
wins for a name in both, `=X:` entries ignored.

Maintainer decisions followed: none (the item has no `## Decisions`).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: Win32 (kernel32: environment API, `CompareStringOrdinal`), shell32 (undocumented `RegenerateUserEnvironment`, unchanged)
**Storage**: N/A (process environment only; nothing stored)
**Testing**: `saltests` (pure rules of `salenvdiff.h`), hidden-desktop probe `specs/445-env-vars-wide/probe/env445_probe.ps1`
**Target Platform**: Windows 11 x64
**Project Type**: desktop application (core `salamand.vcxproj`)
**Performance Goals**: start-up cost unchanged order (a few hundred variables, sort + merge)
**Constraints**: header-only rule (shared code style), no code-page conversion of names or values
**Scale/Scope**: one source file (`salamdr7.cpp`), one new header, saltests, probe

## Constitution Check

- I Build reproducibility: no new dependency; header-only addition. PASS
- II Backward compatibility (baseline 0.1.0): same variables re-added, same option, no stored data. PASS
- III Incremental modernization: a code-page site made wide, upstream names (`CEnvVariables`) kept. PASS
- IV Windows commitment: Win32 API only. PASS
- V Plug-in architecture: no plug-in interface touched. PASS
- VI UI consistency: no UI change, no strings. PASS
- `CLAUDE.md` standing rules: no `A` API for names/values (this removes two); nothing cut; no stored
  data, no network, no `PRIVACY.md` change. PASS

Re-check after design: PASS (unchanged).

## Project Structure

### Documentation (this feature)

```text
specs/445-env-vars-wide/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md, tasks.md, fix-log.md
├── contracts/salenvdiff.md
└── probe/env445_probe.ps1, result_before.txt, result_after.txt
```

### Source Code (repository root)

```text
src/common/salenvdiff.h      # new: SalEnvParseBlock, SalEnvNameCompare, SalEnvFind, SalEnvLauncherOnly
src/salamdr7.cpp             # CEnvVariables made wide, built on salenvdiff.h
src/saltests/saltests.cpp    # TestEnvDiff445 (+ negative control of the old lookup)
```

**Structure Decision**: the pure rules go into a header under `src/common/` (stop-rules §2.5); the
Win32 calls with side effects (`GetEnvironmentStringsW`, `RegenerateUserEnvironment`,
`SetEnvironmentVariableW`) stay in `salamdr7.cpp`.

## Complexity Tracking

None.
