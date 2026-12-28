# Implementation Plan: Phone panel - Close stops a reading, the viewer goes to the next picture

**Branch**: `563-phone-close-next-picture` | **Date**: 2026-12-28 | **Spec**: [spec.md](spec.md)

## Summary

1. **The press** (core): the wait window is not activated by a click, stores the press first, and `ShowSafeWaitWindow` clears only a press that was read (research 1).
   The phone panel closes its wait window at the press.
2. **Next / previous** (core): the panel answers for a phone folder with the name of the file; the copy is made by the file system's `ViewFile` from the idle part of the
   main loop, while the viewer's thread waits and draws (research 2-4). PictView and Database Viewer ask nothing that would copy.

Decisions of the item followed: none in the item.

## Technical Context

**Language/Version**: C++20 (MSVC v143), WinAPI
**Primary Dependencies**: none new
**Storage**: temporary copies in the program's disk cache, as 562
**Testing**: `saltests` (`salwaitpress.h`, `salviewnext.h`); hidden-desktop rows `probe/rows563.ps1` run by the probe of 562; regression: all rows of 562
**Target Platform**: Windows 11 x64
**Project Type**: desktop application (core, plug-ins portables, pictview, dbviewer)
**Constraints**: plug-in interface unchanged; only the simulated device is used
**Scale/Scope**: about 10 files, no new text of the program

## Constitution Check

| Principle | |
|---|---|
| I. Build reproducibility | no new component |
| II. Backward compatibility | interface unchanged; viewers and file systems of others behave as before |
| III. Incremental modernization | pure rules in headers with tests |
| IV. Windows | documented interfaces only |
| V. Plug-in architecture | existing services only |
| VI. UI consistency | the standard wait window |

No violation. Re-checked after the design: the same.

## Project Structure

```text
src/common/salwaitpress.h            the press: taken, read, cleared
src/common/salviewnext.h             copies and their files, which viewers may ask, who takes a request
src/viewnext.h, src/viewnext.cpp     request of a viewer, its run in the idle part, the lock of the copy
src/salamdr1.cpp                     idle part
src/salamdr2.cpp, src/dialogs3.cpp   wait window
src/salamdr6.cpp, src/fileswnb.cpp   question of a viewer and the panel's answer
src/fileswn2.cpp, fileswn5.cpp, zip.cpp, plugins.h, viewer3.cpp   number of the panel, the first copy, "only ask"
src/plugins/portables/wpdsession.*   the window goes at the press
src/plugins/pictview, dbviewer       buttons of a temporary copy
src/saltests/                        tests
```
