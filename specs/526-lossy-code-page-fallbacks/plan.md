# Implementation Plan: Remaining code-page conversions: fix the lossy ones, sort the rest

**Branch**: `526-lossy-code-page-fallbacks` | **Date**: 2026-12-22 | **Spec**: [spec.md](spec.md)

## Summary

Pure rules go into headers of `src/common/` with `saltests` checks: the list of stream names, the shell's display
name (STRRET) as UTF-8, one conversion of text of unknown origin (valid UTF-8 exactly; other bytes by the code page;
low memory is an error, never a code-page reading), the command line of the shell. The sites then use them.
A table sorts every remaining code-page line; a script proves that none is missing; the recommendation on
`activeCodePage=UTF-8` follows from the table.

**Maintainer decisions followed**: one feature, not split. (The one about stop limits concerns the run, see the spec.)

## Technical Context

**Language/Version**: C++20, MSVC v143, pure WinAPI; Python 3 for the table's check. **Dependencies**: none new.
**Testing**: `saltests`; the probe `probe/cp526_sbx.ps1` in Windows Sandbox (before / after), Release build.
**Constraints**: no new UI string where an existing one says it; no plug-in interface change; no fixed path buffer;
no code-page Windows call in the core.
**Scale**: about 15 core files, one plug-in (PictView).

## Constitution Check

Build reproducibility: no new tool in the build. Backward compatibility: no stored data or interface changes; text
from old plug-ins in the code page is read as before. Incremental modernization: existing helpers reused
(`SalWToU8Alloc`, `SalU8ToWAlloc`, `CSalHeapString`). UI consistency: the same dialogs. Pass; re-checked after design: pass.

## Structure

```text
src/common/salstreamlist.h      stream names -> one UTF-8 text on the heap; which lists are not worth a question
src/common/salshellname.h       STRRET -> whole UTF-8 text on the heap
src/common/sallegacytext.h      text of unknown origin -> UTF-16; valid UTF-8 never through the code page
src/common/salcomspec.h         the shell's command line and its limit in UTF-16 units
src/*.cpp                       the sites (research.md, table 1)
src/plugins/pictview/           the message with a path
src/saltests/cp526_tests.inc    checks
specs/526-*/code-page-lines.tsv, check_lines.py, recommendation.md   the sorting
specs/526-*/probe/              the sandbox probe
```
