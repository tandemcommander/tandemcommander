# Implementation Plan: Registry Editor Export never loses the file it replaces

**Branch**: `486-regedt-export-safe-replace` | **Date**: 2026-12-14 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/486-regedt-export-safe-replace/spec.md`

## Summary

`ExportKey` (`src/plugins/regedt/export.cpp`) deleted an existing target before `reg.exe EXPORT` /
`regedit.exe /e` ran; every failure after that lost the file (measured: 4 of 4 failing probe rows).
Now the export goes into a reserved `tcrXXXX.tmp` in the target's folder (`SalCreateTempNextToW`),
`reg.exe` gets `/y` (it may overwrite only that reserved file - no hidden prompt), success is exit
code 0 and a non-empty file, and only then `SalReplaceWithTempW` (feature 105) puts it in the
target's place; a file symbolic link is followed (`SalReplaceTargetOfLinkW`, feature 399). On the
way: the key argument is escaped by the CommandLineToArgvW rules, `regedit.exe` starts with
`__COMPAT_LAYER=RunAsInvoker` (no 740 for a UAC administrator), a missing system folder refuses,
the command line is built at its real length (refused above 32,767), and `ExportKey` returns
whether it succeeded. The pure rules live in the new header-only `src/common/salregexport.h` with
`saltests`. One new UI string (the export kept under its temporary name); `PRIVACY.md` names the
temporary file.

Maintainer decisions followed: none (the item has no `## Decisions`).

## Technical Context

**Language/Version**: C++20 (MSVC v143), WinAPI
**Primary Dependencies**: `src/common/salsafereplace.h` (105, 399), plug-in `splunicode.h`
**Storage**: files (the user's `.reg` target and the temporary file next to it)
**Testing**: `saltests` (`regexport486_tests.inc`), hidden-desktop probe `probe/regexport486_probe.ps1`
**Target Platform**: Windows 11 x64
**Project Type**: desktop application plug-in (`regedt.spl`)
**Performance Goals**: unchanged (one extra rename)
**Constraints**: plug-in ABI unchanged; no registry, installer or network change
**Scale/Scope**: one function of one plug-in, one new header, one string

## Constitution Check

- I Build Reproducibility: no new dependency; header-only rule. PASS
- II Backward Compatibility: same dialog, same files, same strings plus one; ABI untouched. PASS
- III Incremental Modernization: a targeted fix with tests. PASS
- IV Windows Platform Commitment: WinAPI only. PASS
- V Plugin Architecture Preservation: no `spl_*.h` change. PASS
- VI UI Consistency: existing messages reused; the new one in the plug-in's language file, translated. PASS

## Project Structure

### Documentation (this feature)

```text
specs/486-regedt-export-safe-replace/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md, tasks.md
├── contracts/regexport-rules.md
├── fix-log.md
└── probe/regexport486_probe.ps1 (+ result_*.txt)
```

### Source Code (repository root)

```text
src/common/salregexport.h                  new: pure rules (quoting, command, environment, success)
src/plugins/regedt/export.cpp              ExportKey: temporary file, run, check, safe replace
src/plugins/regedt/precomp.h               includes salsafereplace.h, salregexport.h
src/plugins/regedt/lang/lang.rc2, lang.rh  IDS_EXPORTLEFTAT (new string)
src/saltests/regexport486_tests.inc        saltests of the header; saltests.cpp includes and calls it
translations/*/regedt.slt / .origin        refreshed (stop-rules §2.13)
PRIVACY.md                                 Temporary files: the Registry Editor export paragraph
```

**Structure Decision**: the existing plug-in and `src/common` header pattern (474: `salregtoolspolicy.h`).

## Complexity Tracking

None.
