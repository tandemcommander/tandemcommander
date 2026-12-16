# Implementation Plan: Undelete never restores a crafted file or folder name outside the target

**Branch**: `506-undelete-item-names` | **Date**: 2026-12-16 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/506-undelete-item-names/spec.md`

## Summary

Undelete's restore (`CopyOrMoveFromFS` -> `CopyFileList` -> `CopyFile` / `CopyDir` -> `AppendPath`) joins a
deleted item's name, read from the volume, to the target folder as it is; a name `..\..\x` or a folder
`..` writes outside the target (measured on NTFS, FAT12 long names and exFAT: 51 FAIL rows). Now every
item whose name is not one name - the rule of feature 477, `SalCacheTmpNameIsOneComponentU8`, wrapped as
`SalUndeleteItemNameUsableU8` in the plug-in's header-only `src/common/salundeletedisk.h` - gets the
module's Skip / Skip all / Cancel box (`IDS_BADITEMNAME`, new string, 8 languages) before anything of it
is written; the name as read decides first (not numbered as a duplicate, never offered to the
damaged-name dialog), the name finally chosen (after the FAT first-character repair) again. Cancel ends the
whole restore (FALSE of a nested `CopyFileList` now reaches the top; the top level keeps its old result
handling). On the way: the panel listing leaves out a folder named exactly `..` (memory leak beside the
up-dir), the partial-recovery question's No skips only that file (it ended the rest of its folder), and
`CopyDir` restores the shown source path after a cancelled damaged-name dialog.

Maintainer decisions followed: the 2026-12-15 decision (binding) - every case of *Expected* measured before
and after (probe `undel506_probe.ps1`, NTFS / FAT / exFAT, Copy and Move), the probes of the area's earlier
features re-run (114 with 148's rows, 115, 489, 491), negative controls (the rule off, the nested-cancel
propagation off), an independent review that re-runs the measurements; all in `fix-log.md`.

## Technical Context

**Language/Version**: C++20, MSVC v143
**Primary Dependencies**: plug-in API (`spl_*.h`, unchanged), header-only rules under `src/common/`
**Storage**: N/A (files written into the user's target folder)
**Testing**: `saltests` (pure rule), GUI probe on the hidden desktop (`undel506_probe.ps1`)
**Target Platform**: Windows 11 x64
**Project Type**: desktop application, plug-in `undelete`
**Performance Goals**: one name scan per restored item (negligible)
**Constraints**: plug-in ABI unchanged; UTF-8 names; never cut a path
**Scale/Scope**: `src/plugins/undelete/fs2.cpp`, `undelete.h`, `undelete.rh2`, `lang/lang.rc2`; `src/common/salundeletedisk.h`; `src/saltests/saltests.cpp`; translations of module `undelete`

## Constitution Check

- I Build reproducibility: no new dependency - PASS.
- II Backward compatibility: plug-in interface untouched; well-named items restore as before (probes of the area) - PASS.
- III Incremental modernization: a local rule + box - PASS.
- IV Windows commitment / V plug-in architecture: unchanged - PASS.
- VI UI consistency: the standard Skip / Skip all / Cancel error box, as feature 491's stream box - PASS.

## Project Structure

### Documentation (this feature)

```text
specs/506-undelete-item-names/
├── plan.md, research.md, data-model.md, quickstart.md, contracts/item-name-rule.md
├── fix-log.md, closing-report.md
├── probe/ make_images506.py, undel506_probe.ps1, result_*.txt
└── tasks.md
```

### Source Code (repository root)

```text
src/common/salundeletedisk.h        SalUndeleteItemNameUsableU8 (includes salcachename.h)
src/saltests/saltests.cpp           TestUndeleteItemName506
src/plugins/undelete/fs2.cpp        CFileList::RenameDuplicateFiles, CopyFile, CopyDir, CopyFileList,
                                    SkipBadItemName (new), ListCurrentPath, CopyOrMoveFromFS
src/plugins/undelete/undelete.h     SkipAllBadItemNames, SkipBadItemName
src/plugins/undelete/undelete.rh2   IDS_BADITEMNAME 107
src/plugins/undelete/lang/lang.rc2  its English text
translations/*/undelete.slt|.origin the refresh (stop-rules 2.13)
```

**Structure Decision**: all changes inside the Undelete plug-in and its shared header; no core change.

## Complexity Tracking

None.
