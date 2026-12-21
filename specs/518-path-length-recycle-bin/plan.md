# Implementation Plan: Delete to the Recycle Bin - lengths as Windows counts them, nothing lost silently, the result reported

**Branch**: `518-path-length-recycle-bin` | **Date**: 2026-12-21 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/518-path-length-recycle-bin/spec.md`

## Summary

The program's own Delete to the Recycle Bin (panel, Find window, masks mode) moves from
`SHFileOperationW` to one shared helper built on `IFileOperation` with a progress sink per selected
item. The sink stops the system's delete before any item the system would destroy instead of
recycling (`PreDeleteItem` without `TSF_DELETE_RECYCLE_IF_POSSIBLE`): such items are set aside, the
rest continues in a new operation (the system destroys every later item once it destroyed one -
measured), the panel and the Find window ask once "cannot be moved to the Recycle Bin ... delete
permanently?", and afterwards name every item still present that the user did not decline. Lengths
are measured by one header-only rule (`src/common/salpathfits.h`) in UTF-16 units against the target's
limit; the byte checks at the three sites of the item go.

Maintainer decisions followed (spec *Maintainer decisions*):

- **Lengths follow Windows** (binding): every check of this feature counts UTF-16 units of the WTF-8
  text with `SalPathFitsU8`; the Recycle Bin limit is the one the system applies at the moment,
  asked item by item, never a byte count or a guess.
- **As good as Windows or better** (binding): everything the system allows is used (no pre-emptive
  refusal, the sink lets every recyclable item through, up to the system's parse limit); the Recycle
  Bin operation runs out of process in the system's surrogate `dllhost.exe` (not long-path aware, like
  Explorer), so it recycles as deep as Explorer - a path whose short (8.3) form fits 259 units; the program's own
  process (259 units) only when the surrogate does not start (review 8).
- **One feature, never split** (binding): all of the item - length rule, panel, Find, masks mode,
  report, CLAUDE.md rule, translations - in this feature.
- **Ten attempts / reviews**: procedure, not followed as a decision (the batch instructions apply the
  same counts).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: Win32, Shell (`IFileOperation`, `IFileOperationProgressSink`,
`SHCreateItemFromParsingName`, `SHGetSettings`), the core's UTF-8 helpers (`SalU8ToW`, `SalWToU8`)
**Storage**: none (no setting, no registry value)
**Testing**: `saltests` (pure rules: `salpathfits.h`, `salshdelete.h`), hidden-desktop GUI probe
`probe/rb518_probe.ps1` driving the program's F8 / Find Delete / masks mode on fixtures under `%TEMP%`
**Target Platform**: Windows 11, x64
**Project Type**: desktop application (core `salamand`)
**Performance Goals**: no measurable change for ordinary deletes (one shell operation when nothing is
set aside; one more per item set aside)
**Constraints**: never a permanent delete without the user's Yes on the Recycle Bin route; never cut
a path; UTF-8 / WTF-8 names (`SalU8ToW` strict); no plug-in ABI change
**Scale/Scope**: 4 call sites (`fileswn8.cpp` DeleteThroughRecycleBin + FilesAction confirmation,
`finddlg2.cpp` OnDelete, `worker.cpp` SalRecycleSingleItem / DoDeleteFile / DoDeleteDir), one new core
unit, two pure headers, 5 new strings x 8 languages

## Constitution Check

| Principle | Status |
|---|---|
| I Build reproducibility | new `.cpp` added to `salamand.vcxproj`; no new dependency (shell32 / ole32 already linked) |
| II Backward compatibility | bug fix, no setting changes. The Recycle Bin confirmation keeps its condition (Windows' own "Display delete confirmation" setting) but is now asked by the program - justified: the system's questions come in an order that destroys items without a question (measurement 7); recorded in CHANGELOG |
| III Incremental modernization | pure rules in `src/common/` headers with saltests; the shell work in one core unit |
| IV Windows commitment | uses the documented `IFileOperation` sink; follows Windows' own limits and settings |
| V Plugin architecture | no plug-in interface change |
| VI UI consistency | the program's existing message boxes (`SalMessageBox` / `CMessageBox`), no new dialog template |

Gate: PASS (re-checked after design: PASS).

## Project Structure

### Documentation (this feature)

```text
specs/518-path-length-recycle-bin/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md, tasks.md, fix-log.md
├── contracts/shell-delete.md      # the helper's contract (internal)
├── checklists/requirements.md
└── probe/                          # rbmeasure.cpp, rbm2.cpp (system measurements), rb518_probe.ps1
```

### Source Code (repository root)

```text
src/common/salpathfits.h      # NEW header-only: UTF-16 length rule per target
src/common/salshdelete.h      # NEW header-only: item states, the result of one shell operation -> states, what is reported, next batch
src/salshdelete.h/.cpp        # NEW core unit: CShellDelete (IFileOperation + per-item veto sink), questions and report helpers
src/fileswn8.cpp              # DeleteThroughRecycleBin -> CShellDelete; FilesAction asks "move to the Recycle Bin?" when Windows asks
src/finddlg2.cpp              # CFindDialog::OnDelete -> CShellDelete, report, list update
src/worker.cpp                # SalRecycleSingleItem -> CShellDelete (silent, one item); byte checks removed
src/texts.rh2, src/lang/texts.rc2   # 5 strings in free slots 14152, 14154, 14160-14162
src/vcxproj/salamand.vcxproj(.filters)  # the new unit
src/saltests/saltests.cpp + rb518_tests.inc   # checks of both headers
CLAUDE.md                     # standing rule: lengths counted as Windows counts them
translations/*/salamand.slt|.origin  # the two-stage refresh
```

**Structure Decision**: core only; pure decisions header-only under `src/common/` (testable without
COM), the COM code in one core unit used by three callers.

## Design

1. `SalPathFitsU8(text, target)` / `SalUtf16UnitsU8(text)`: targets `SAL_PATHFIT_CLASSIC` (< 260 units),
   `SAL_PATHFIT_EXTENDED` (prefix + units < 32,767: `\\?\` = 4, `\\?\UNC\` replaces `\\` = +6),
   `SAL_PATHFIT_SHELLITEM` (<= the measured parse limit, see research R4), `SAL_PATHFIT_NAME` (<= 255).
2. `CShellDelete`: items (UTF-8 path, wide path, state, HRESULT). `Run(owner, mode)`:
   - mode Recycle: loop of operations; flags `FOF_ALLOWUNDO | FOFX_RECYCLEONDELETE | FOF_NOCONFIRMATION`
     (+ `FOF_SILENT` for the worker); never `FOF_NOERRORUI` (the system's Retry / Cancel stays); per-item
     sink vetoes with `HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE)`; after each operation the pure
     classifier sets the states; the next operation starts after the vetoed item; a user cancel stops.
   - mode Permanent: one operation, `FOF_NOCONFIRMATION` (the program asked) or system questions on
     (Find with Shift: as before), no veto.
   - COM: `CoInitializeEx(STA)` around the run when the thread has none.
3. Callers: panel and Find: confirm (when Windows asks) -> Recycle run -> set-aside question -> Permanent
   run on Yes -> report (`SalShowShellDeleteReport`). Worker: Recycle run of one item, silent; state
   -> error code / text for its own error box.
4. Strings: confirmation, set-aside question, report, "... and N more", worker's "too long for the
   Recycle Bin" text.

## Complexity Tracking

None.
