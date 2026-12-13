# Implementation Plan: Another user cannot hang or misguide the program's start through its shared kernel objects

**Branch**: `473-user-namespace-mutexes` | **Date**: 2026-12-13 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/473-user-namespace-mutexes/spec.md`

## Summary

The configuration lock (`CLoadSaveToRegistryMutex`, `dialogs4.cpp`), the first-instance mark
(`CTaskList::Init`, `tasklist.cpp`) and the legacy-configuration session mark
(`HoldLegacyConfigSession` / `CfgMigLegacySessionRuns`, `mainwnd2.cpp`) move from
`Global\TandemCommander<Name>_<SID>` (Everyone descriptor) into one private namespace per user:
boundary `TandemCommanderUser` + the user's SID, alias `TandemCommander`, descriptor and object
descriptors granting only the user's SID and SYSTEM. Windows refuses to create a namespace whose
boundary holds a SID the caller's token does not have (measured, research R1), so another account
cannot create the objects first. The namespace is opened once per process and kept open
(`SalUserNamespace*` in `salamdr6.cpp`). Fallback when it is unavailable: `Local\` names with the
same user-only descriptor; the first-instance mark fails closed.

The configuration lock's wait becomes bounded: the outermost entry of a thread waits 20 s, then the
waiting thread shows a Retry / Cancel box (English built in before the language module, else
`IDS_CFGLOCK_TIMEOUT`); Cancel continues without the lock and switches the process to short (1 s)
silent waits until the lock is obtained again; nested entries never wait; an unattended close never
shows the box and keeps waiting. The decisions are pure (`src/common/salcfglock.h`, saltests).

Maintainer decisions followed: none (the item has none).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: Win32 only (`CreateBoundaryDescriptorW`, `AddSIDToBoundaryDescriptor`,
`CreatePrivateNamespaceW`, `OpenPrivateNamespaceW`, `ConvertStringSecurityDescriptorToSecurityDescriptorW`)
**Storage**: none (no registry value, no file)
**Testing**: `saltests` (pure rules of `salcfglock.h`); GUI probe `probe/mutexsquat_probe.ps1` on the
hidden desktop (rows CTL, LOADSAVE, FIRSTCTL, FIRST, LEGACYCTL, LEGACY, TIMEOUT, NSFOREIGN)
**Target Platform**: Windows 11 x64 (private namespaces exist since Vista)
**Project Type**: desktop application (core `salamand.vcxproj`)
**Performance Goals**: no measurable start-up change; the namespace is created once per process
**Constraints**: plug-in ABI untouched; `PRIVACY.md` unaffected; UTF-8 rules (wide APIs for names)
**Scale/Scope**: 3 objects, ~6 sites; 1 new UI string (`salamand` module, .slt refresh)

## Constitution Check

| Principle | Check |
|---|---|
| I Build reproducibility | No new dependency; a header under `src/common/` and code in existing files - no project file change. PASS |
| II Backward compatibility | Inter-process object names are the product's own identity (not a predecessor's); the change is a security fix of those names. Behaviour for users: identical except where the old code hung forever (now a box after 20 s). Transitional limit: a 0.6.0 copy still running in another session does not share the lock with the new version (spec Clarifications) - documented in the changelog. PASS with the documented limit |
| III Incremental modernization | Local change of three objects; legacy Czech comments kept. PASS |
| IV Windows commitment | Pure Win32. PASS |
| V Plug-in architecture | `IsFirstInstance3OrLater` keeps its meaning; no ABI change. PASS |
| VI UI consistency | The box is a system message box, as the start-up registry errors (`regwork.cpp`) already are; no new dialog template. PASS |

Post-design re-check: unchanged (PASS).

## Project Structure

### Documentation (this feature)

```text
specs/473-user-namespace-mutexes/
├── plan.md, research.md, data-model.md, quickstart.md
├── contracts/user-namespace.md
├── probe/mutexsquat_probe.ps1, result_before.txt, result_after.txt
├── fix-log.md
└── tasks.md
```

### Source Code (repository root)

```text
src/common/salcfglock.h          # new: pure rules - names, wait / ask / leave decisions
src/saltests/cfglock473_tests.inc  # new: checks; included by saltests.cpp
src/salamdr6.cpp, src/salamand.h # SalUserNamespaceOpen / SalUserCreateMutex / SalUserOpenMutex
src/dialogs4.cpp, src/cfgdlg.h   # CLoadSaveToRegistryMutex: namespace object, bounded wait, box
src/tasklist.cpp                 # first-instance mark in the namespace (fail closed)
src/mainwnd2.cpp                 # legacy-session mark in the namespace
src/texts.rh2, src/lang/texts.rc2  # IDS_CFGLOCK_TIMEOUT (13761, free slot of bundle 860)
translations/*/salamand.slt|.origin  # refresh (stop-rules §2.13)
```

**Structure Decision**: existing core files; the pure rules header-only under `src/common/` like
`salslgpick.h` (472).

## Complexity Tracking

None.
