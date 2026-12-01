# Implementation Plan: Viewer Find finds non-ASCII text in a file shown in a code page

**Branch**: `446-viewer-find-codepage` | **Date**: 2026-12-01 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/446-viewer-find-codepage/spec.md`

## Summary

The internal viewer's Find compares the Find field's UTF-8 bytes with the viewer's buffer, which
for content shown in a code page holds the file's bytes converted (Coding menu table) into the
system ANSI code page. The fix converts the search text, at each search, into the bytes of the
encoding the viewer shows: a pure rule `SalViewerFindBytes` (`src/common/salviewfind.h`, saltests)
gives the code-page bytes (round trip checked, no best fit, never cut) or refuses; the viewer's
`CM_FINDNEXT` / `CM_FINDPREV` / `CM_FINDSET` prepares `SearchData` / `RegExp` from it right
before searching; for code-page content the UTF-8 bytes are a second pass (review 1: a UTF-8 file
the viewer shows as code-page content kept being found), and a text the code page cannot hold is
searched only as UTF-8 and, not found, answered by a new message with the reason (one string in a
free slot, 12358). UTF-8 content, a 65001 ANSI code page and hex mode keep the old bytes. The
invalid-regular-expression message shows the typed pattern.

Maintainer decisions followed: the item has none.

## Technical Context

**Language/Version**: C++20 (MSVC v143), WinAPI
**Primary Dependencies**: none new (`MultiByteToWideChar` / `WideCharToMultiByte`)
**Storage**: none (no setting, no registry change)
**Testing**: `saltests` (`TestViewerFindBytes446`); hidden-desktop probe `specs/446-viewer-find-codepage/probe/find446_probe.ps1` (style of 398's `seed398_probe.ps1`); regressions 398's and 397's probes
**Target Platform**: Windows 11 x64
**Project Type**: desktop application (core module `salamand`)
**Performance Goals**: conversion of at most 200 bytes per search - negligible
**Constraints**: never cut the text (refuse); UTF-8 / WTF-8 names rule (no `CP_ACP` round trip of names - this is search text for code-page content, which is exactly what the viewer draws); `.slt` refresh for the new string
**Scale/Scope**: `src/viewer.h`, `src/viewer3.cpp`, `src/common/salviewfind.h`, `src/texts.rh2`, `src/lang/texts.rc2`, `src/saltests/saltests.cpp`, translations of `salamand`

## Constitution Check

- I Build reproducibility: header-only rule, no new dependency - PASS.
- II Backward compatibility: a defect fix (a word shown was unfindable); ASCII text, UTF-8 content and hex mode give the same bytes as before; the UTF-8 bytes stay a second pass for code-page content, so nothing found before 446 is lost (review 1) - PASS.
- III Incremental modernization: change limited to the viewer's search preparation - PASS.
- IV Windows: WinAPI code-page functions - PASS.
- V Plugin architecture: no plug-in interface touched - PASS.
- VI UI consistency: a message box with the standard `SalMessageBox`, no new dialog - PASS.
- Release documentation: a `CHANGELOG.md` entry under `[Unreleased]` - PASS.

Post-design re-check: unchanged, PASS.

## Project Structure

### Documentation (this feature)

```text
specs/446-viewer-find-codepage/
├── plan.md, research.md, data-model.md, quickstart.md
├── contracts/viewer-find-bytes.md
├── fix-log.md
├── probe/find446_probe.ps1, result_*.txt
└── tasks.md
```

### Source Code (repository root)

```text
src/common/salviewfind.h      new: SalViewerFindBytes (pure rule)
src/viewer.h                  InitFindDialog only copies; PrepareFindPattern declared
src/viewer3.cpp               PrepareFindPattern; CM_FINDNEXT prepares before searching, second UTF-8 pass, the not-found message with the reason, regexp error shows typed pattern
src/texts.rh2, src/lang/texts.rc2   IDS_VIEWERFIND_NOTINCP (12358)
src/saltests/saltests.cpp     TestViewerFindBytes446
translations/*/salamand.slt|.origin  the new string
```

**Structure Decision**: core only; pure rule in `src/common/` per the project's rule for pure decisions.

## Complexity Tracking

None.
