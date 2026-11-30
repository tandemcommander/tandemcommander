# Implementation Plan: Portable Devices - copy, move, delete, create folder and rename

**Branch**: `433-portables-file-ops` | **Date**: 2026-11-30 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/433-portables-file-ops/spec.md`

## Summary

The Portables plug-in (`pd:`) is browse-only: it advertises no file-operation service. The plug-in gets
the services Copy / Move from the device to a disk folder, Copy / Move from a disk folder to the device,
Delete, Create Directory and Quick Rename, built on six WPD primitives (list, read, write, create folder,
delete one object, rename). Data safety follows the project's rules: a disk file is replaced through a
temporary file (`salsafereplace.h`, 105); a device file is replaced by rename-aside → write → delete-old;
a move removes its source only after a verified complete copy; a folder is deleted only when everything in
it is gone. Device names Windows cannot hold are refused, never changed. A simulated device in the Debug
build (environment variable `TC_WPD_FAKE_DEVICE`) lets a hidden-desktop probe drive every operation.

Maintainer decisions followed: none (the item has none).

## Technical Context

**Language/Version**: C++20 (MSVC v143), plug-in with ATL (no WinLib)
**Primary Dependencies**: Windows Portable Devices API (`PortableDeviceApi.lib`, already linked), the plug-in API (`spl_fs.h`, `spl_gen.h`)
**Storage**: N/A (files on the device and the disk)
**Testing**: `saltests` (pure rules in `src/common/salwpdrules.h`), a hidden-desktop probe with the simulated device
**Target Platform**: Windows 11 x64
**Project Type**: desktop application plug-in
**Performance Goals**: transfers in the device's optimal chunk (as the driver reports), no whole-file buffering
**Constraints**: plug-in interface unchanged (110); no network; nothing new stored; UTF-8 (WTF-8) names, nothing cut
**Scale/Scope**: about 1500 lines in `src/plugins/portables/`, ~25 strings in its language module

## Constitution Check

| Principle | Check |
|---|---|
| I. Build reproducibility | no new dependency; WPD libs already linked; vendored only | PASS |
| II. Backward compatibility | plug-in ABI untouched; existing browse behaviour unchanged; no stored data changed | PASS |
| III. Incremental modernization | new code in modern C++ beside the upstream framework; the framework is not rewritten | PASS |
| IV. Windows commitment | WPD is the Windows API for portable devices | PASS |
| V. Plug-in architecture | only the plug-in implements the existing FS services; the core is not changed | PASS |
| VI. UI consistency | the program's standard dialogs (copy, overwrite, error, question, wait window) | PASS |

Post-design re-check: PASS (no violation; Complexity Tracking empty).

## Project Structure

### Documentation (this feature)

```text
specs/433-portables-file-ops/
├── plan.md, research.md, data-model.md, quickstart.md
├── contracts/fake-device.md
├── fix-log.md, closing-report.md
├── probe/wpd433_probe.ps1, probe/result_*.txt
└── tasks.md
```

### Source Code

```text
src/common/salwpdrules.h                 # pure rules (name equality, move removal, target path, aside name)
src/saltests/saltests.cpp                # TestWpdRules433
src/plugins/portables/
├── wpdobjects.h / .cpp                  # NEW: WPD primitives on an opened device (list/read/write/mkdir/delete/rename)
├── wpdops.h / .cpp                      # NEW: the operations (contexts, dialogs, recursion, safety)
├── wpdfake.h / .cpp                     # NEW: simulated device, _DEBUG only
├── wpdfs.h / .cpp                       # services + overrides (CopyOrMoveFromFS, CopyOrMoveFromDiskToFS, Delete, CreateDir, QuickRename) + ResolveFolder
├── device.cpp                           # the simulated device joins the list / Open (Debug)
├── lang/lang.rc, lang/lang.rh           # new strings
└── vcxproj/portables.vcxproj(.filters)  # new files
translations/<lang>/portables.slt/.origin
```

**Structure Decision**: everything stays in the plug-in except the pure rules header (shared with
`saltests`, header-only as the standing rule asks for plug-ins).

## Complexity Tracking

(none)
