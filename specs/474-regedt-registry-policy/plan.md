# Implementation Plan: The Registry Editor plug-in honours the DisableRegistryTools policy

**Branch**: `474-regedt-registry-policy` | **Date**: 2026-12-13 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/474-regedt-registry-policy/spec.md`

## Summary

The Registry Editor plug-in (`src/plugins/regedt`, on by default) reads the Windows policy
`DisableRegistryTools` (user and machine policy keys `...\CurrentVersion\Policies\System`) at every
entry into the registry and, when it is non-zero, refuses with a message instead of browsing,
editing, searching or exporting. The decision is a pure header-only rule
(`src/common/salregtoolspolicy.h`, `saltests`); the plug-in owns the two registry reads and a
Debug-only seam (`TC_PROBE_REGTOOLS_USER_KEY` / `TC_PROBE_REGTOOLS_MACHINE_KEY`, scratch keys under
HKCU) for the hidden-desktop probe. One new string in the plug-in's string table (free id 1155 in an
existing bundle), refreshed for every enabled language; the plug-in's manual says it.

Maintainer decisions followed: none (the item has no `## Decisions`).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: Win32 registry API, the plug-in interface (`spl_*.h`, unchanged)
**Storage**: reads two registry values; writes nothing
**Testing**: `saltests` (pure rule, negative control), hidden-desktop probe `regtools474_probe.ps1`
**Target Platform**: Windows 11 x64
**Project Type**: desktop application plug-in
**Performance Goals**: one `RegOpenKeyExW` + `RegQueryValueExW` per hive per user action (microseconds)
**Constraints**: plug-in ABI unchanged; no `A` API for names; portable-site check (`// portable:` marker); Release never reads the seam
**Scale/Scope**: ~10 entry points of one plug-in

## Constitution Check

| Principle | Check |
|---|---|
| I Build reproducibility | no new dependency; the header is vendored in `src/common` |
| II Backward compatibility | with no policy value (every current user) behaviour is identical; no stored data or registry layout changes |
| III Incremental modernization | a local change in one plug-in plus one pure header |
| IV Windows commitment | honours a Windows Group Policy setting the way Windows' Registry Editor does |
| V Plug-in architecture | no change to `spl_*.h` or `LAST_VERSION_OF_SALAMANDER`; the plug-in decides inside its own entry points |
| VI UI consistency | the refusal uses the plug-in's existing error box; menus unchanged |

Gate: PASS (pre- and post-design).

## Design

1. `src/common/salregtoolspolicy.h` (header-only, no Windows types beyond `DWORD`/`BYTE` from `<windows.h>`):
   - `SalRegToolsPolicyValue(DWORD type, const BYTE* data, DWORD size, DWORD* value)` -> `true` when the
     raw value is a policy number: `REG_DWORD` or `REG_BINARY` of exactly 4 bytes (little-endian);
     any other type or size -> `false` (ignored, as absent).
   - `SalRegToolsPolicyBlocks(bool userHas, DWORD user, bool machineHas, DWORD machine)` -> `true` when
     either present value is non-zero.
2. Plug-in reader (`src/plugins/regedt/utils.cpp` / `utils.h`):
   - `BOOL RegistryToolsBlocked()` - reads `DisableRegistryTools` from
     `HKCU\Software\Microsoft\Windows\CurrentVersion\Policies\System` (`// portable: system read`) and
     the same path under HKLM; a missing key / value / read error = absent for that hive.
     Debug only: when either seam variable is set (non-empty, shorter than 200 characters), the user
     hive is read from `HKCU\<TC_PROBE_REGTOOLS_USER_KEY>` and the machine hive from
     `HKCU\<TC_PROBE_REGTOOLS_MACHINE_KEY>`, an unset one counting as absent; the real keys are then not read.
   - `BOOL RefuseIfRegistryToolsBlocked(HWND parent)` - `TRUE` when blocked, after the box
     `IDS_REGTOOLSDISABLED` (last error cleared so no system text is appended).
3. Gates (each returns the API's "failed / cancelled" result before any registry access):
   - `CPluginFSInterface::ChangePath` (fs2.cpp) - box, `FALSE` (= no path of this FS is accessible:
     the core does not show the registry, an FS already in a panel is left);
   - `CPluginFSInterface::ListCurrentPath` - silent `FALSE` (the core then calls `ChangePath`, which tells);
   - FS operations: `QuickRename`, `CreateDir`, `ViewFile`, `Delete`, `ContextMenu`, `EditNewFile`,
     `CopyOrMoveFromFS`, `OpenFindDialog`, `OpenActiveFolder`, and `CPluginInterfaceForFS::ExecuteOnFS`;
   - free functions `EditValue` (fs.cpp) and `ExportKey` (export.cpp, also after its dialog);
   - `CPluginInterfaceForMenuExt::ExecuteMenuItem` for `MID_FIND`, `MID_NEWKEY`, `MID_NEWVAL`, `MID_EXPORT`
     (not `MID_FOCUS`, which only posts a path change that `ChangePath` checks);
   - Find window: `CFindDialog::StartSearch` and the result's *Focus* (`CMD_FINDFOCUS`) before its key check.
4. String `IDS_REGTOOLSDISABLED` = 1155 (free slot of the bundle 1152-1167):
   "Registry editing has been disabled by your administrator (the Windows policy DisableRegistryTools)."
5. Manual: `src/plugins/regedt/help/hh/regedt/introduction_intro.htm` - one paragraph.
6. Translations: §2.13 refresh of module `regedt`.

## Project Structure

### Documentation (this feature)

```text
specs/474-regedt-registry-policy/
├── plan.md, research.md, data-model.md, quickstart.md
├── contracts/regtools-policy.md   (the rule, the seam, the refusal)
├── probe/regtools474_probe.ps1
├── fix-log.md, closing-report.md
└── tasks.md
```

### Source Code (repository root)

```text
src/common/salregtoolspolicy.h          new, pure rule
src/saltests/saltests.cpp               TestRegToolsPolicy474
src/plugins/regedt/utils.cpp, utils.h   reader + refusal helper
src/plugins/regedt/fs.cpp, fs2.cpp, fs3.cpp, fs5.cpp, menu.cpp, export.cpp, finddlg2.cpp   gates
src/plugins/regedt/regedt.rh2, lang/lang.rc2   the string
src/plugins/regedt/help/hh/regedt/introduction_intro.htm   manual
translations/*/regedt.slt (+ .origin)    refresh
```

**Structure Decision**: plug-in-local change plus a header-only rule, the pattern of 189 / 257 / 292.

## Complexity Tracking

None.
