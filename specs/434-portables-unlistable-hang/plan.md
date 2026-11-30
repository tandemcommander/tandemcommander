# Implementation Plan: A device folder that cannot be listed no longer hangs the program

**Branch**: `434-portables-unlistable-hang` | **Date**: 2026-11-30 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/434-portables-unlistable-hang/spec.md`

## Summary

Opening or refreshing a Portable Devices folder in which the device cannot describe one object hangs
the program: `CFxPluginFSInterface::ListCurrentPath` fails, the core's change-and-list loop asks
`ChangePath` for the same path expecting it to be shortened (plug-in contract, `spl_fs.h`), and the
framework's `ChangePath` accepts the same path again forever. The fix keeps to the plug-in framework
(`src/plugins/portables/fxfs.*`): a failed listing records the path and the device's error;
the next `ChangePath` consumes the record and, when it asks for that same path, shows the error once
and changes to the parent (or reports "no path accessible" at the top level). The pure decision goes
to `src/common/salwpdrules.h` (`SalWpdAfterFailedListing`) with `saltests` checks. The probe row
`LIST-FAIL` of feature 433 runs by default and checks responsiveness, one error box and the parent
folder; the probe's `-Portable` switch refuses a tree that is not the portable edition (finding on
the way: run against the normal Debug tree it wrote into the installed edition's key).

Maintainer decisions followed: none (the item has no `## Decisions`).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: WinAPI, Windows Portable Devices COM API; plug-in API (`spl_fs.h`, unchanged)
**Storage**: N/A (no settings, no registry change)
**Testing**: `saltests` (pure rule), GUI probe `specs/433-portables-file-ops/probe/wpd433_probe.ps1`
on the hidden desktop with the Debug simulated device (`TC_WPD_FAKE_DEVICE`, seam `~failprops`),
portable copy (`-Portable`)
**Target Platform**: Windows 11 x64
**Project Type**: desktop application, plug-in `portables`
**Performance Goals**: no hang; at most one extra `ChangePath` pass per path level
**Constraints**: plug-in ABI unchanged; no new UI string; core loop unchanged
**Scale/Scope**: 2 source files of the plug-in + 1 shared header + saltests + the probe

## Constitution Check

- I Build reproducibility: no new dependency, vendored tree unchanged - PASS.
- II Backward compatibility: plug-in ABI and `LAST_VERSION_OF_SALAMANDER` unchanged; folders that list
  behave as before - PASS.
- III Incremental modernization: a local fix of upstream framework code - PASS.
- IV Windows commitment: WinAPI only - PASS.
- V Plug-in architecture preservation: the fix makes the plug-in honour the existing `ChangePath`
  contract; the core is not changed - PASS.
- VI UI consistency: the existing change-path error box of the plug-in is reused - PASS.

Re-check after design: unchanged, PASS.

## Project Structure

### Documentation (this feature)

```text
specs/434-portables-unlistable-hang/
├── plan.md
├── research.md
├── data-model.md
├── quickstart.md
├── contracts/changepath-after-failed-listing.md
├── fix-log.md
├── probe/ (results)
└── tasks.md
```

### Source Code (repository root)

```text
src/common/salwpdrules.h                     # + SalWpdAfterFailedListing (pure rule)
src/saltests/saltests.cpp                    # + checks of the rule
src/plugins/portables/fxfs.h                 # + the failed-listing record (path + HRESULT)
src/plugins/portables/fxfs.cpp               # ListCurrentPath records, ChangePath consumes
specs/433-portables-file-ops/probe/wpd433_probe.ps1   # LIST-FAIL by default, real checks; -Portable guard
```

**Structure Decision**: the plug-in's framework class owns the contract; the shared header holds the
decision so `saltests` can check it without the GUI.

## Complexity Tracking

None.
