# Implementation Plan: Local long paths in the FTP client and long new names in Batch Rename

**Branch**: `529-ftp-local-long-paths` | **Date**: 2026-12-22 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/529-ftp-local-long-paths/spec.md` (from backlog item
`ftp-local-long-paths`; carries over the work of the stopped run `282-renamer-long-new-name`)

## Summary

The FTP client keeps every local path of a transfer (the folder a download writes into, the file
an upload reads, the folders it lists, creates and deletes) in fixed buffers of 260 bytes; a local
folder of 260+ bytes (90 CJK letters) fails every download, upload and move (probe before: 16 of 21
rows FAIL). Batch Rename builds the new name in a 260-byte buffer and refuses longer names
("Expanded string is too large."), refuses a subfolder walk below 260 bytes, cuts manual-mode lines
at the edit's wrapped display lines, crashes on a regular expression over a long name (282's review
2) and takes patterns of at most 519 bytes.

Approach: every local path of both plug-ins moves to heap storage and is measured in UTF-16 units
against the Windows limit of the long-path form (the plug-ins already open files through `\\?\`,
`SplU8ToWExtAlloc`): `SAL_PATHFIT_EXTENDED` (32,766 units with the prefix), names 255 units
(`SAL_PATHFIT_NAME`). Longer is refused with the existing messages, never cut. One new pure rule in
`src/common/salpathfits.h` (`SalPathJoinUnitsU8` / `SalPathJoinFitsU8` / `SalPathNameRoomU8`)
with `saltests` checks serves both plug-ins; the FTP automatic rename shortens in units at whole
characters through it.

**Maintainer decisions followed** (spec *Maintainer decisions*):

1. *Path and name lengths follow Windows ... (2026-12-20)* - **binding**: every limit of this plan
   is counted in UTF-16 units at the limit Windows has at that place (long-path form 32,766 units
   with its prefix, a name 255 units, a pattern 32,767 units = the largest edit text); no byte
   limit remains on a path this feature touches.
2. *This item is one feature and is never split ... (2026-12-20)* - **binding**: FTP and Batch
   Rename are implemented in this one feature.
3. *Stop rules 2 and 3 count ten here ... (2026-12-20)* - not followed (procedure); the run keeps
   the batch's limits (ten) anyway.

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: WinAPI; the plug-in interface 113 (`SalamanderGeneral` services:
`SalPathAppend(path, name, size)` takes any size, `SalCreateDirectoryEx`, `SalGetFileAttributes`,
`SalIsValidFileNameComponent` / `SalMakeValidFileNameComponent` (255 units), `GetPanelPath`);
winliblt (`CTransferInfo`, `WinLibSetTextLimit`)
**Storage**: registry (Renamer's options and histories under the plug-in's key)
**Testing**: `saltests` (new checks of the join rule); GUI probes on the hidden desktop:
`probe/ftp529_probe.ps1` (passive FTP against the loopback server `ftpmini385.py`),
`probe/ren529_probe.ps1` (Batch Rename rows of 282 + new rows); regression probes of 215 (FTP),
199 / 206 / 207 / 209 / 210 / 254 (Renamer)
**Target Platform**: Windows 11 x64
**Project Type**: desktop application, two plug-ins (`ftp`, `renamer`) + one `src/common` header
**Performance Goals**: no measurable change; heap buffers are allocated once per disk-thread
lifetime / per dialog, not per byte written
**Constraints**: plug-in ABI unchanged (no new service, interface stays 113); stored values longer
than an older build reads get registry names of their own (standing rule 525); never cut a path;
walks are loops (528); probes only in passive FTP mode on loopback (teammate rule of run 527)
**Scale/Scope**: about 15 sites in the FTP plug-in (`operats*.cpp`, `datacon*.cpp`), about 20 in
Renamer (`crenamer*`, `rendlg*`, `preview*`, `regexp.cpp`, `utils.cpp`, `dialogs.cpp`,
`renamer.cpp`, `menu.cpp`)

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

| Principle | Check | Result |
|---|---|---|
| I Build reproducibility | no new dependency, vendored code only, `build.cmd` unchanged | PASS |
| II Backward compatibility (baseline 0.1.0) | plug-in ABI untouched; settings of older versions load unchanged (old names read first); a longer value is stored under a new name an older build does not read (it keeps its default / history up to that entry) | PASS |
| III Incremental modernization | buffers changed in place, upstream names kept, no rewrite of the queue | PASS |
| IV Windows commitment | limits are the Windows limits (long-path form) - the maintainer's decision 1 | PASS |
| V Plugin architecture preservation | changes stay inside the two plug-ins and a header-only rule in `src/common` | PASS |
| VI UI consistency | no new dialog or string: the existing "too long" / "Expanded string is too large." / "Unable to read directory because of too long path name" messages are reused | PASS |

Post-design re-check: PASS (no violation; *Complexity Tracking* empty).

## Project Structure

### Documentation (this feature)

```text
specs/529-ftp-local-long-paths/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md
├── contracts/registry-values.md   # the Renamer's long stored values
├── carried-282/                   # the record of the stopped run 282
├── probe/                         # ftp529_probe.ps1, ren529_probe.ps1, results
├── fix-log.md
└── tasks.md
```

### Source Code (repository root)

```text
src/common/salpathfits.h           # + SalPathJoinUnitsU8 / SalPathJoinFitsU8 / SalPathNameRoomU8
src/saltests/saltests.cpp          # checks of the new rule
src/plugins/ftp/
├── operats.h                      # CFTPDiskWork Path/Name heap, CFTPFileToClose FileName heap
├── operats1.cpp                   # SolveErrorOnItem: diskPath/diskName heap
├── operats3.cpp                   # InitDiskWork: no cut, TooLong by units
├── operats5.cpp                   # disk thread: fullName/nameBackup heap, joins by units, autorename in units
├── operats6.cpp, operatsa.cpp     # explore of the local target / source folder
├── datacon.h, datacon1.cpp        # TgtDiskFileName heap
└── ctrlcon5.cpp                   # DownloadOneFile's caller of SetDirectFlushParams (checked)
src/plugins/renamer/
├── crenamer.h/.cpp                # options and Root on the long sizes; Rename's joins; RESubst error
├── crename2.cpp                   # variables over long names (checked)
├── regexp.cpp                     # _resetstkoflw after a stack overflow
├── rendlg.h/.cpp, rendlg2.cpp     # Root, LoadSubdir as a loop, manual mode's real lines
├── preview.h/.cpp                 # manual line from the real lines
├── utils.h/.cpp                   # GetManualLineU8 (real lines), histories with long names
├── dialogs.cpp                    # HistoryComboBox limit 32,767 units
├── renamer.cpp                    # load/save of the histories and options
└── menu.cpp                       # the panel-folder check by units
```

**Structure Decision**: the existing plug-in folders; one pure rule in `src/common/salpathfits.h`
(the header plug-ins already include for `SalPathFitsU8`).

## Complexity Tracking

No constitution violation.
