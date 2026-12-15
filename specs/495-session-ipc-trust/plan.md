# Implementation Plan: Another program of the session cannot crash, steer or freeze the program through its shared process list and copy-hook memory

**Branch**: `495-session-ipc-trust` | **Date**: 2026-12-15 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/495-session-ipc-trust/spec.md`

## Summary

The process list (`CTaskList`, `src/tasklist.cpp`) and the copy-hook memory (`InitSalShLib`,
`src/salshlib.cpp`) get session objects of one class only: names
`<base>_<user SID>_<integrity RID hex>` (after the portable scope of feature 428), descriptor
`D:P(A;;GA;;;<user SID>)(A;;GA;;;SY)S:(ML;;NWNRNX;;;S-1-16-<RID>)`. An object found existing is
used only when its owner is the user or the token's default owner and its label is not below the
copy's level (`SalIpcObjectTrusted`); the mapped view must hold the whole structure
(`VirtualQuery`). Otherwise the program runs without the list (fail closed).

Every reader of the list reads the count once and bounds it to 500 (`SalIpcClampCount`); the
control thread carries out a command from its local copy with the text fields forced to end
inside their fields. The copy-hook objects and the paste listener are created only after the shell
extension was registered (`SalShExtRegistered`); the control thread rebuilds its wait set when the
paste event appears (a process-local re-arm event). Every wait of the program on the copy-hook
mutex is bounded to 5 s (`SalShExtLockSharedMem`), a timeout skips the step. The first-instance
mark (feature 473) no longer depends on the list's success.

The settings import's "another copy runs" check adds a process snapshot (same session, same image
path, unreadable path counts) and counts an unavailable or busy list as "another copy may run".
The Everyone helper `CreateAccessableSecurityAttributes` is removed from the core; the shell
extension's logging copy gets its `GetLengthSid` argument fixed; the shell extension's copy hook
and the developer tool salbreak build the same scoped names. Pure rules in
`src/common/salipcobj.h` (C-compatible: the shell extension is C), covered by saltests.

Maintainer decisions followed: none (the item has none).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143; the shell extension is C
**Primary Dependencies**: Win32 only (`ConvertStringSecurityDescriptorToSecurityDescriptorW`,
`GetSecurityInfo`, `GetTokenInformation`, `ConvertSidToStringSidW`, `VirtualQuery`,
`CreateToolhelp32Snapshot`, `QueryFullProcessImageNameW`)
**Storage**: none (no registry value, no file)
**Testing**: saltests (`ipcobj495_tests.inc`); GUI probe `probe/ipcsquat_probe.ps1` on the hidden
desktop (rows DESC, COUNTSTART, COUNTTASKS, SMALL, SQUATLOW, HOLD, PASTE, controls BREAKCTL,
ACTIVATE)
**Target Platform**: Windows 11 x64
**Project Type**: desktop application (core `salamand.vcxproj`; `salextx86/x64` C projects)
**Performance Goals**: no measurable start-up change
**Constraints**: plug-in ABI untouched; `PRIVACY.md` unaffected (nothing stored, nothing sent);
the shared structures' layout unchanged; wide APIs for names (UTF-8 rule)
**Scale/Scope**: ~8 core files, 1 new header, 2 shell-extension files, salbreak

## Constitution Check

| Principle | Check |
|---|---|
| I Build reproducibility | One header under `src/common/`, code in existing files, no project change. PASS |
| II Backward compatibility | Object names are the product's own inter-process identity, not configuration; layout unchanged. Limits (documented in the changelog): 0.6.0 and older copies and this version no longer see each other in the Tasks dialog / "only one instance"; an elevated and a normal copy are separate classes. PASS with the documented limit |
| III Incremental modernization | Local change; legacy Czech comments kept. PASS |
| IV Windows commitment | Pure Win32. PASS |
| V Plug-in architecture | No plug-in API change (`GetInstanceScopeSuffix` unchanged). PASS |
| VI UI consistency | No UI change (no string, no dialog). PASS |

Post-design re-check: unchanged (PASS).

## Project Structure

### Documentation (this feature)

```text
specs/495-session-ipc-trust/
├── plan.md, research.md, data-model.md, quickstart.md
├── contracts/session-ipc.md
├── probe/ipcsquat_probe.ps1, result_*.txt
├── fix-log.md, closing-report.md
└── checklists/requirements.md
```

### Source Code (repository root)

```text
src/common/salipcobj.h        new: pure rules (name, SDDL, clamp, view size, trust, text bound)
src/saltests/ipcobj495_tests.inc, saltests.cpp   unit rules
src/salamdr6.cpp, salamand.h  SalIpc* runtime helpers (identity, attributes, trust, view); the
                              Everyone helper removed
src/tasklist.cpp, tasklist.h  the list: names, descriptor, trust, clamp, local copy, re-arm,
                              first-instance mark independent of the list
src/salshlib.cpp, salshlib.h  copy-hook objects only when registered; bounded lock helper
src/salamdr1.cpp              InitSalShLib after the registration, only when registered
src/mainwnd3.cpp, fileswn9.cpp, shellib.cpp, shellsup.cpp   bounded copy-hook waits
src/cfgimport.cpp             another-copy check: list + process snapshot
src/shellext/copyhook.c, shellext.c   scoped names; GetLengthSid fixed
tools/salbreak/tasklist.cpp   scoped names
```

**Structure Decision**: existing core files plus one header-only rule file.

## Complexity Tracking

None.
