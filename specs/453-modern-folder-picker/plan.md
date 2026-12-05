# Implementation Plan: The modern Windows folder picker; Change Directory without its hint link

**Branch**: `453-modern-folder-picker` | **Date**: 2026-12-05 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/453-modern-folder-picker/spec.md` (backlog item `modern-folder-picker`)

## Summary

Every *Browse* for a folder shows the old `SHBrowseForFolder` tree; the core's version sets the
caption with the code-page `SetWindowText`, so a UTF-8 caption (Change Directory's, read with
`SalGetWindowTextU8`) is garbled, and the dialog stays light. The plan replaces the dialog of
both pickers - the core's `GetTargetDirectory` (`shellib.cpp`) and the plug-ins' helper
`SplBrowseForFolderU8` (`splfiledlg.h`) - with one header-only modern picker,
`src/common/salfolderpick.h`: `IFileOpenDialog` with `FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM`,
the wide title, the start folder chosen by a pure rule (the folder or its nearest existing
parent; only absolute local / UNC paths) checked by `saltests`. What a caller receives does not
change (UTF-8 for the core, code page for plug-ins through the service, NetHood shortcuts
resolved, too long refused). The Change Directory dialog loses `IDC_CHANGEDIR_HINT` and
`IDS_CHANGEDIR_HINT`; the `salamand` translations are refreshed (stop-rules §2.13).

**Maintainer decisions followed** (spec *Clarifications* > *Maintainer decisions*):
1. *Replace the folder picker completely with the modern standard Windows folder picker* -
   binding: both pickers of the program are replaced, no fallback to the old dialog.
2. *Remove the clickable "path hints" hyperlink of the Change Directory dialog entirely* -
   binding: the control, its code and its string are removed.

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: WinAPI / Shell (`IFileOpenDialog`, `IShellItem`,
`SHCreateItemFromParsingName`, `SHGetKnownFolderItem`) - part of Windows, nothing new to vendor
**Storage**: N/A (nothing stored; the dialog's own remembered state is Windows')
**Testing**: `saltests` (pure start-folder rule), hidden-desktop probe `mfp453_probe.ps1`,
plug-in builds (PictView, UnCAB, Undelete, FTP)
**Target Platform**: Windows 11+ x64 (`_WIN32_WINNT=0x0601` in the props - the interfaces exist
since Vista)
**Project Type**: desktop application (core + plug-ins)
**Performance Goals**: the picker opens as fast as the standard Open dialog; the start-folder
rule tries at most one folder per path component
**Constraints**: plug-in ABI unchanged (`GetTargetDirectory` signature and encodings,
`SplBrowseForFolderU8` signature); never cut a path (`IDS_TOOLONGPATH`); UTF-8 / WTF-8 paths;
COM is initialised on the calling thread (as for the old dialog)
**Scale/Scope**: 1 new header, ~10 core call sites (title strings to UTF-8), 1 forwarder, 1
plug-in helper, 1 dialog resource + 1 string, translations of `salamand` (8 languages)

## Constitution Check

| Principle | Status |
|---|---|
| I. Build reproducibility | PASS - no new dependency, `build.cmd` unchanged |
| II. Backward compatibility | PASS with justification - the dialog's look changes (the maintainer's binding decision, documented here and in `CHANGELOG.md`); what every route returns is unchanged (FR-004); plug-in binary compatibility kept (FR-007) |
| III. Incremental modernization | PASS - only the two pickers and their callers' title strings are touched |
| IV. Windows commitment | PASS - the standard Windows dialog, Windows 11+ |
| V. Plug-in architecture | PASS - no interface change; the interface comment in `spl_gen.h` documents that the centre argument is ignored now and the comment is a text line of the picker (review 2) |
| VI. UI consistency | PASS - the standard themed system dialog, as the program's Open / Save dialogs; nothing process-wide altered (no `SetPreferredAppMode`) |

Re-checked after Phase 1: unchanged.

## Project Structure

### Documentation (this feature)

```text
specs/453-modern-folder-picker/
├── plan.md, research.md, data-model.md, quickstart.md
├── contracts/folder-picker.md
├── checklists/requirements.md
├── probe/mfp453_probe.ps1, result_*.txt
├── fix-log.md, closing-report.md
└── tasks.md
```

### Source Code (repository root)

```text
src/common/salfolderpick.h          NEW: pure start-folder rule + SalPickFolderW (IFileOpenDialog)
src/shellib.cpp                     GetTargetDirectoryAux -> SalPickFolderW; DirectoryBrowse removed
src/shellib.h                       GetTargetDirectory: UTF-8 title and comment, centre ignored (comment)
src/zip.cpp                         CSalamanderGeneral::GetTargetDirectory: plug-in title / initDir -> UTF-8
src/salamdr3.cpp, dialogs2.cpp, dialogs5.cpp, execute.cpp, fileswn0.cpp, fileswn3.cpp,
src/finddlg1.cpp, toolbar6.cpp      titles LoadStr -> LoadStrU8
src/plugins/shared/splfiledlg.h     SplBrowseForFolderU8 -> SalPickFolderW; old callback removed
src/plugins/shared/spl_gen.h        interface comment only
src/dialogs3.cpp                    CChangeDirDlg: the hyperlink removed
src/lang/lang.rc, lang.rh           IDC_CHANGEDIR_HINT control removed
src/lang/texts.rc2, src/texts.rh2   IDS_CHANGEDIR_HINT removed
src/saltests/saltests.cpp           TestFolderPick453
translations/*/salamand.slt|.origin refreshed (stop-rules §2.13)
```

**Structure Decision**: the shared rule follows the project's header-only pattern
(`salshelllink.h`, `salnameorder.h`): the core includes it from `src/common/`, the plug-ins'
`splfiledlg.h` includes it relatively (`../../common/salfolderpick.h`), `saltests` tests its pure
part.

## Complexity Tracking

None.
