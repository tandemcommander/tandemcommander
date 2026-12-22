# Implementation Plan: UTF-16 text and letters outside the code page

**Branch**: `530-viewer-utf16-text` | **Date**: 2026-12-22 | **Spec**: [spec.md](spec.md)

## Summary

The internal viewer, Find Files and the DB Viewer's Find work with whole characters of any language. One shared rule
(`saltextenc.h`) says what encoding a content has; one shared search (`saltextsearch.h`, `salregexu.h`) finds a text
or an expression in it. The viewer keeps its byte-offset model; for UTF-8 and UTF-16 content a separate layout path
walks whole characters and counts display cells. Code-page content and hex mode keep their code untouched.

Item decisions followed: one feature, never split. The decision about ten attempts is a procedure (spec: not followed
as a design decision; the batch's own limits say the same).

## Technical Context

**Language/Version**: C++20, MSVC v143; pure WinAPI
**Primary Dependencies**: none new (`LCMapStringEx`, `GetStringTypeW` of the system)
**Storage**: DB Viewer's find history: the same registry values, now real Unicode text (see research D9)
**Testing**: `saltests` (pure rules), GUI probe `probe/utf530_probe.ps1`, speed `probe/speed530.ps1`, regression probes 446, 398, 397, 311
**Target Platform**: Windows 11+ x64
**Project Type**: desktop application (core + plug-in)
**Performance Goals**: ASCII search at most 5 % slower; a large UTF-16 file opens at once
**Constraints**: plug-in interface unchanged; no new UI text; viewer buffer 60,000 bytes (a request holds at most 30,000)
**Scale/Scope**: `viewer*.cpp`, `find.cpp`, `finddlg1.cpp`, DB Viewer `renmain.cpp` / `dbviewer.cpp` / `dialogs.*`, 4 headers in `src/common`, manual pages

## Constitution Check

| Principle | Result |
|---|---|
| I. Build reproducibility | no new dependency; headers only, new test file in `saltests` |
| II. Backward compatibility | code-page content, hex mode and code-page databases keep their code paths; history values stay readable by older versions |
| III. Incremental modernization | byte paths stay for legacy content, a wide path is added beside them |
| IV. Windows commitment | system case and character tables |
| V. Plug-in architecture | no interface change; the plug-in compiles the shared headers |
| VI. UI consistency | encodings listed as "UTF-8" is today; no new texts |

Re-checked after the design: no violation.

## Design

1. **`src/common/saltextenc.h`** - `SalTextDetect` (mark, strict UTF-8, certain UTF-16), `SalTextMaybeUtf16` (Find
   Files only), `SalTextDecode` (one code point, whole pairs), `SalTextCharStart`, `SalTextCells` (0 / 1 / 2 cells),
   `SalTextFold`, `SalTextIsWordChar`.
2. **`src/common/saltextsearch.h`** - `CSalTextPattern`: the text as code points with their case variants encoded for
   one target; forward and backward search in a memory block by a skip table over byte sets, then a whole check;
   whole-word check by the neighbours.
3. **`src/common/salregexu.h`** - `CSalRegExpU`: the syntax and the errors of the present engine on code points;
   explicit stack and visited bits (time and memory bounded by expression x line, no recursion over the text);
   backward by the reversed expression.
4. **`src/common/saltextlayout.h`** - the stepper that places one character on a line (tab, cells, wrap) - the only
   place that decides it; used by painting, by line search backwards and by offset <-> column.
5. **Viewer** - `ContentEncoding != VCE_LEGACY` takes the wide functions: line ends, wrap, paint, offset mapping,
   keyboard and double-click selection, find, copy, drag, Copy to file; menu items; common switch function.
6. **Find Files** - `CGrepData` gets the prepared forms; the content test detects the encoding from the first bytes
   of the mapped file and searches the forms that apply. An ASCII text in a file that is not UTF-16 stays on the
   present byte search.
7. **DB Viewer** - the find text is UTF-8 with 200 characters; Unicode databases use 2 and 3 on UTF-16 cells; for a
   code-page database the text is converted exactly and the present services are used.

## Project Structure

```text
specs/530-viewer-utf16-text/  spec, plan, research, data-model, contracts/text-rules.md, quickstart, tasks, fix-log, probe/
src/common/       saltextenc.h saltextsearch.h salregexu.h saltextlayout.h
src/              viewer.h viewer.cpp viewer2.cpp viewer3.cpp find.h find.cpp finddlg1.cpp resource.rh2
src/plugins/dbviewer/  dialogs.* dbviewer.cpp renmain.cpp renderer header
src/saltests/     textenc530_tests.inc
help/src/hh/salamand/  viewer and find pages
```

## Complexity Tracking

No violation to justify.
