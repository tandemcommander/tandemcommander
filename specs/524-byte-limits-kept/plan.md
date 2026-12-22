# Implementation Plan: Path limits counted as Windows counts them - the limits kept by 097 and 101 opened

**Branch**: `524-byte-limits-kept` | **Date**: 2026-12-22 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/524-byte-limits-kept/spec.md`

## Summary

Every place the backlog item names stops limiting paths in UTF-8 bytes. Each limit becomes the one
Windows has at that place, counted in UTF-16 units with the one length rule of feature 518
(`SalPathFitsU8`, `src/common/salpathfits.h`, two new targets for places measured in `research.md`),
and every buffer behind a relaxed check is enlarged or moved to the heap **first**. Places: external
archivers (7-Zip: Windows' limit; RAR: 259 units), `-L/-R/-A` at start-up and in the hand-over to a
running copy (shared memory grows by 16 bytes at its end, an older copy gets only what it can hold),
hot paths, Compare Directories (plus Skip for an unreadable item), *Copy Selected To...* (a long-path
copy that asks before replacing), User Menu (first item, arguments, initial folder, icon), the rescue
path, the shared in-place list edit and the archiver auto-configuration list, and the `-c` cut (a
finding on the way).

**Maintainer decisions followed** (spec *Clarifications*): lengths follow Windows in UTF-16 units and
the limit of the place; the 097/101 limits are open; use what Windows allows even beyond its own tools
(short-form fallback for a program's current folder and an icon file); one feature, never split. The
fifth decision (ten attempts / reviews) is procedure - the run keeps it by the batch instructions.

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: Win32 API only (CreateProcessW, file mappings, DuplicateHandle, ExtractIconExW, CopyFileExW)
**Storage**: registry configuration under `HKCU\Software\Tandem Commander\Settings` - value names and types unchanged; only longer texts
**Testing**: `saltests` (pure rules), hidden-desktop GUI probe `probe/pr524_probe.ps1`, measurement tool `probe/m524.cpp`
**Target Platform**: Windows 11 x64
**Project Type**: desktop application (pure WinAPI)
**Performance Goals**: no measurable change (no per-file work added; heap buffers replace stack arrays)
**Constraints**: plug-in ABI unchanged (append-only, nothing appended); shared-memory layout only grows at its end; no new UI string unless unavoidable (Skip question and the overwrite question reuse existing strings where they exist)
**Scale/Scope**: ~15 source files of the core

## Constitution Check

- I Build reproducibility: no new dependency. PASS
- II Backward compatibility: every case that worked keeps working; shared memory works with older copies in both directions (R5); the configuration keeps its value names; plug-ins see no change. PASS
- III Incremental modernization: only the buffers on the named paths change. PASS
- IV Windows commitment: Win32 only. PASS
- V Plug-in architecture: `SALCFG_IFPATHISINACCESSIBLEGOTO` keeps its contract; plug-ins older than 107 keep 259 bytes. PASS
- VI UI consistency: existing messages (`IDS_TOOLONGPATH`, `IDS_TOOLONGNAME`) reused; a new question only if no existing string fits. PASS

## Design by area

### A. Length rule (`src/common/salpathfits.h`, saltests)
- New targets of `SalPathFitsU8`: `SAL_PATHFIT_WORKDIR` (folder + its trailing backslash <= 259 units,
  R1) and `SAL_PATHFIT_CMDLINE` (<= 32,766 units, R4). Plus `SalExternalArchiverTakesLongPaths(uid)`
  (7-Zip yes, RAR no) and `SalCmdLinePathFitsOlderCopy(path)` (< 520 bytes: an older copy's field) in a
  new header `src/common/sallonglimits.h` (pure, header-only).

### B. External archivers (`pack1.cpp`, `pack2.cpp`, `pack3.cpp`, `pack.h`, `salplugver.h`)
- `PackArchiveNameFitsHandler` for `SAL_ARCHIVE_HANDLER_EXTERNAL` gets the archiver: 7-Zip -> the
  extended limit, RAR -> 259 units (units, not bytes). Plug-ins keep `SalArchiveNameFitsHandler`.
- Command lines on the heap (`PACK_CMDLINE_MAXLEN` -> a units-checked heap buffer), temporary folder
  and list names in `CSalMaxPathBuffer`, the expansion buffer of `SPackExpData` on the heap.
- Working folder: `PackExpandInitDir` into a heap buffer; `SAL_PATHFIT_WORKDIR` or the short form, else
  `IDS_PACKERR_IDIRERR` / too-long message (helper `SalFitWorkingDir`).
- Inner archive path (`archiveRoot`) unchanged (plug-in interface).

### C. `-L/-R/-A`, `-c` (`tasklist.h/.cpp`, `salamdr1.cpp`, `salamdr2.cpp`, `mainwnd2.cpp`, `mainwnd3.cpp`)
- In-process: parse into heap strings (`CCommandLinePanelPaths`); the shared fields get a copy only when
  it fits 520 bytes.
- Hand-over per research R5 (capability in `Reserved1`, `Version = 2`, unnamed mapping duplicated by the
  receiver). Receiver: control thread copies the long paths into a global under `CommandLineParamsCS`;
  `ApplyCommandLineParams` and the start-up path use them.
- `-c`: a path that does not fit `ConfigurationName` is refused with a message box (not cut).

### D. Hot paths (`mainwnd1.cpp`, `fileswn1.cpp`, `dialogs4.cpp`, `jumplist.cpp`, `cfgimport.cpp`, `drivelst.cpp`, `salamdr3.cpp`, `execute.cpp`)
- `HOTPATHITEM_MAXPATH` stack arrays become heap buffers sized from the stored length; assigning refuses
  only a path over Windows' limit; `GetExpandedHotPath` expands into `SAL_MAX_PATH_UTF8` heap buffers
  and checks the result with `SAL_PATHFIT_EXTENDED`; the configuration page edit limit grows; the jump
  list leaves out (never cuts) an entry its own argument limit cannot take.

### E. Compare Directories (`mainwnd5.cpp`)
- All path buffers `CSalMaxPathBuffer`/heap; the "too long" check becomes `SAL_PATHFIT_EXTENDED`
  (whatever the program can open). An unreadable folder or file: a question Skip / Cancel (existing
  error dialog with Skip if one exists, else a Yes/No question built from existing strings).

### F. *Copy Selected To...* (`salamdr3.cpp`)
- Items whose source and target fit 259 units go through `SHFileOperationW` as now; longer ones are
  copied by the program: target folders created (`\\?\` form), an existing target asks before replacing
  (No keeps it), `CopyFileW` of the extended forms; a failure is reported.

### G. User Menu (`mainwnd4.cpp`, `salamdr3.cpp`, `mainwnd2.cpp`, `dialogs4.cpp`, `usermenu.h`)
- First item's folder and name, `firstItemDir`, `prevItemDir`, `lastCdDir`, `initDir`, `ExpandCommand2`'s
  `fileName`/`dosName` on the heap; refusal only when the folder the command runs in does not fit
  `SAL_PATHFIT_WORKDIR` (short form tried) or a variable's value does not fit the command line.
- Arguments: units of the command line (`SAL_PATHFIT_CMDLINE`) instead of 32,772 bytes.
- Initial folder and icon file: loaded, edited and stored whole; the icon read through the short form
  when longer than 259 units.

### H. Rescue path (`cfgdlg.h`, `salamdr6.cpp`, `fileswn2.cpp`, `dialogs5.cpp`, `mainwnd2.cpp`, `zip.cpp`)
- `Configuration.IfPathIsInaccessibleGoTo` -> heap string; `GetIfPathIsInaccessibleGoTo(path, size)`;
  callers' buffers `SAL_MAX_PATH_UTF8`; settings field limit grows; plug-in value per R7.

### I. Shared list edit and archiver auto-configuration (`edtlbwnd.cpp/.h`, `packac.cpp`, owners)
- Buffer `3 * MAX_PATH`, 259 units; `packac.cpp` copies with the real size and sets `Cut` when a stored
  path does not fit (never stored cut); every owner audited.

### J. Probe and records
- `probe/pr524_probe.ps1` (hidden desktop, registry backup/restore): rows per area at 259/260 units
  with ASCII, accented, CJK and emoji names; before = build of `main`, after = the branch.

## Project Structure

### Documentation (this feature)

```text
specs/524-byte-limits-kept/
├── spec.md  plan.md  research.md  data-model.md  quickstart.md  tasks.md
├── contracts/ (hand-over of command-line paths between copies)
├── fix-log.md  closing-report.md
└── probe/ (m524.cpp, lpa.manifest, pr524_probe.ps1, results)
```

### Source Code (repository root)

```text
src/common/salpathfits.h, src/common/sallonglimits.h (new), src/saltests/saltests.cpp
src/pack.h, pack1.cpp, pack2.cpp, pack3.cpp
src/tasklist.h, tasklist.cpp, salamdr1.cpp, mainwnd2.cpp, mainwnd3.cpp
src/mainwnd.h, mainwnd1.cpp, fileswn1.cpp, dialogs4.cpp, jumplist.cpp, cfgimport.cpp, drivelst.cpp
src/mainwnd5.cpp, salamdr3.cpp, mainwnd4.cpp, usermenu.h
src/cfgdlg.h, salamdr6.cpp, fileswn2.cpp, dialogs5.cpp, zip.cpp, consts.h
src/edtlbwnd.h, edtlbwnd.cpp, packac.cpp (+ owners)
```

**Structure Decision**: the existing core; pure rules header-only under `src/common/`.

## Complexity Tracking

| Item | Why needed | Simpler alternative rejected because |
|---|---|---|
| Unnamed mapping duplicated across processes for long `-L/-R/-A` | the shared block cannot grow when an older copy created it | a large shared block fails whenever an older copy started first (R5) |
