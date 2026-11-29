# Implementation Plan: Code Viewer search - reuse the Find window text and the last term, select it

**Branch**: `432-viewer-find-state` | **Date**: 2026-11-29 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/432-viewer-find-state/spec.md` (backlog item
`prohlizec-souboru-vylepseni-hledani`, GitHub #27)

## Summary

The Code Viewer gets the program's viewer find state through two methods appended to
`CSalamanderGeneralAbstract` (plug-in interface **110**): `GetViewerFindStateW` reads the text
(UTF-16) and the Case / Whole words / Hex / Regular flags, `SetViewerFindStateW` writes the text with
Case / Whole words (Hex and Regular off, the direction kept) and adds the text to `ViewerHistory`.
The core guards `GlobalFindDialog` and `ViewerHistory` with one critical section taken at every
access. The Code Viewer reads the state in `ViewFile` for each new window, writes its term back at
every search, keeps its term in a `std::wstring` (never cut) and opens its Find dialog with the term
selected. Pure rules (flag packing, fit checks, the UTF-16 / WTF-8 conversions, which read state a new
window takes) live in header-only `src/common/salviewerfind.h` with `saltests` checks.

Maintainer decisions followed (item `## Decisions`, all binding):

1. Option A - a pair of methods appended to `CSalamanderGeneralAbstract`, read and write the core's
   viewer find state; interface 110, contract `contracts/plugin-api-110.md`, `spl_vers.h` history.
2. The core's state is the one shared state; the Code Viewer reads it per new window (in `ViewFile`)
   and writes back after every search; no plug-in store; persistence is `VIEWER_FINDTEXT_REG`.
3. Any thread; one critical section at every core access of `GlobalFindDialog` (also
   `viewer3.cpp`'s `WM_DESTROY` write); refuse, never cut, on read and on write; the Code Viewer
   ignores a Hex / Regular state.
4. The write adds the term to `ViewerHistory` like `UpdateInternalViewerData`; no history method.

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: WinAPI; the plug-in interface (`src/plugins/shared/spl_gen.h`); WebView2
host of the Code Viewer (unchanged)
**Storage**: the existing viewer configuration (`VIEWER_FINDTEXT_REG` and the viewer flags,
`ViewerHistory`) - no new value
**Testing**: `saltests` (pure header), hidden-desktop probe `probe/cvfind432_probe.ps1`
**Target Platform**: Windows 11 x64
**Project Type**: desktop application + plug-in
**Performance Goals**: none beyond "instant" - a few string copies per search
**Constraints**: plug-in ABI append-only; any-thread calls; no cut text; no new UI string
**Scale/Scope**: core (`viewer.cpp/.h`, `viewer2.cpp`, `viewer3.cpp`, `finddlg1.cpp`, `mainwnd2.cpp`,
`cfgimport.cpp`, `plugins.h`, `zip.cpp`), `spl_gen.h`, `spl_vers.h`, codeview (`viewer.cpp/.h`),
`src/common/salviewerfind.h`, `saltests.cpp`, docs

## Constitution Check

- **I. Build reproducibility**: no new dependency, no NuGet - PASS.
- **II. Backward compatibility**: the ABI change is a pure vtable append (plug-ins built for 104-109
  load and run unchanged). New behaviour of the Code Viewer (start with the shared term) is the
  maintainer's decision and is the built-in viewer's existing behaviour; point 1 stays gated by the
  existing *Copy find text* option - PASS.
- **III. Incremental modernization**: only the touched sites change; the guard is added at the
  existing accesses - PASS.
- **IV. Windows**: WinAPI only - PASS.
- **V. Plug-in architecture**: the interface is documented before the change (contract in
  `contracts/plugin-api-110.md`, `architecture/06-plugin-architecture.md`) - PASS.
- **VI. UI consistency**: no new dialog or string; the Find dialog's term selected like the
  program's other dialogs - PASS.
- Standing rules: UTF-8 / WTF-8 (the interface is UTF-16, converted with `SalWToU8` / `SalU8ToW`);
  never cut (read and write refuse); no `A` API, no `CP_ACP` - PASS.

Post-design re-check: unchanged, PASS.

## Project Structure

### Documentation (this feature)

```text
specs/432-viewer-find-state/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md, tasks.md, fix-log.md
├── contracts/plugin-api-110.md
└── probe/cvfind432_probe.ps1, result_*.txt
```

### Source Code

```text
src/common/salviewerfind.h        new, header-only pure rules (saltests)
src/plugins/shared/spl_gen.h      SALVIEWERFIND_* + two methods appended
src/plugins/shared/spl_vers.h     110 history entry, LAST_VERSION_OF_SALAMANDER 110
src/plugins.h, src/zip.cpp        CSalamanderGeneral implementation
src/viewer.h, src/viewer.cpp      the guard, Get/Store helpers, HistoryComboBox guard parameter
src/viewer2.cpp, src/viewer3.cpp  new window start / closed window write under the guard
src/finddlg1.cpp                  UpdateInternalViewerData under the guard
src/mainwnd2.cpp                  configuration save / load under the guard
src/cfgimport.cpp                 the settings import's ViewerHistory write under the guard
src/plugins/codeview/viewer.h/.cpp  read in ViewFile, write in DoFind, std::wstring term, selection
src/saltests/saltests.cpp         TestViewerFind432
architecture/06-plugin-architecture.md     the two methods
```

**Structure Decision**: the existing core / plug-in layout; one new header under `src/common/`.

## Complexity Tracking

None.
