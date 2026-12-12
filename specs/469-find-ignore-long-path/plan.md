# Implementation Plan: Long paths in Find's ignore list

**Branch**: `469-find-ignore-long-path` | **Date**: 2026-12-12 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/469-find-ignore-long-path/spec.md`

## Summary

The ignore list of Find copies each item's path into the edit list box's 260-byte buffer with
`strcpy` (heap overwrite of `CEditListBox`, measured), the configuration loader reads a stored
path into 260 bytes (an error box at the start, the item emptied and saved empty, the empty item
then ignores every subfolder), and `CFindIgnore::Prepare` drops the whole list for a path of
520+ bytes. The fix:

1. a header-only rule `src/common/salelbtext.h` (saltests): `SalElbDisplayCopyU8` (whole, or cut at
   a whole letter, display only) and `SalElbEditKeepsStored` (an edit handed back equal to the
   shown cut text keeps the stored text);
2. `CFindIgnoreDialog` (finddlg2.cpp) displays through it and keeps the whole path on an unchanged
   edit; `CFindOptionsDialog`'s inline 468 code uses the same helper (no behaviour change);
3. `CFindIgnore::Load` (find.cpp) reads the value at its own size (`GetSize` + heap buffer);
4. `CFindIgnore::Prepare` uses a heap buffer of the path's length, no 2*MAX_PATH refusal;
5. (review 1) `EDTLB_DISPINFO::Cut`: the owner reports a cut display and `CEditListBox::OnBeginEdit`
   refuses the in-place edit of such an item with an existing message (`src/edtlbwnd.*`).

Maintainer decisions followed: none (the item has none).

## Technical Context

**Language/Version**: C++20 (MSVC v143), pure WinAPI
**Primary Dependencies**: none new
**Storage**: registry `HKCU\Software\Tandem Commander\Settings\Configuration\Find Ignore\<n>` (`Path`
REG_SZ, `Enabled`) - layout unchanged
**Testing**: `saltests` (header rule), GUI probe `probe/find469_probe.ps1` on the hidden desktop
**Target Platform**: Windows 11 x64
**Project Type**: desktop application
**Performance Goals**: n/a (a few items)
**Constraints**: the edit list box's `Buffer[MAX_PATH]` stays (every owner shares it); UTF-8/WTF-8
paths; a path is never cut when stored
**Scale/Scope**: 2 source files of the core + 1 new header + saltests

## Constitution Check

- I Build reproducibility: no new dependency; header-only rule. PASS
- II Backward compatibility: registry layout unchanged; values written by older versions (<= 259
  bytes) load as before; longer ones now load instead of failing. PASS
- III Incremental modernization: local fixes at the defective sites. PASS
- IV Windows: n/a. PASS
- V Plug-in architecture: no plug-in interface change (`edtlbwnd.h` is core-internal). PASS
- VI UI consistency: no new string, no dialog change; the display cut is the one Find options use. PASS

Re-check after design: unchanged, PASS.

## Project Structure

### Documentation (this feature)

```text
specs/469-find-ignore-long-path/
├── plan.md, research.md, data-model.md, quickstart.md, contracts/elb-long-text.md
├── fix-log.md, closing-report.md
├── probe/find469_probe.ps1, probe/result_*.txt
└── tasks.md
```

### Source Code (repository root)

```text
src/common/salelbtext.h          new: display copy + keep-whole rule (header-only)
src/saltests/elb469_tests.inc    new: its checks; included and called from saltests.cpp
src/finddlg2.cpp                 CFindIgnoreDialog and CFindOptionsDialog EDTLBN_GETDISPINFO
src/find.cpp                     CFindIgnore::Load, CFindIgnore::Prepare
```

**Structure Decision**: the existing core layout; the pure rule in `src/common/` with saltests
(CLAUDE.md working method).

## Complexity Tracking

None.
