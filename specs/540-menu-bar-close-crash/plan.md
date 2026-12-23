# Implementation Plan: Closing a window while its menu is open never crashes the program

**Branch**: `540-menu-bar-close-crash` | **Date**: 2026-12-23 | **Spec**: [spec.md](spec.md)

## Summary

The defect is in the core's menu, so the fix is there and every window with the shared menu gets it without a rebuild.
Three rules: (1) a close request that waits in the thread's queue ends the menu and is carried out after it;
(2) a menu whose window was destroyed anyway ends at once and touches no window any more; (3) a menu bar or menu
destroyed inside its own loop is deleted only when the loop is off the stack. Maintainer decisions followed: the item
is done whole, never split (binding); the other one is about the procedure.

## Technical Context

**Language/Version**: C++20, MSVC v143, MSBuild
**Primary Dependencies**: Win32 only; nothing new
**Testing**: `saltests` for the pure rules; `probe/menuclose_probe.ps1` on the hidden desktop, before and after
**Target Platform**: Windows 11 x64
**Constraints**: plug-in interface, texts, stored data unchanged
**Performance**: a counter per call of the menu bar's window procedure

## Constitution Check

| Principle | Result |
|---|---|
| I Build reproducibility | PASS - one header added |
| II Backward compatibility | PASS - older plug-ins get the fix; the interface is unchanged |
| III Incremental modernization | PASS - the existing loops are kept |
| IV Windows commitment | PASS |
| V Plug-in architecture | PASS - `DestroyMenuBar` / `DestroyMenuPopup` keep their contract |
| VI UI consistency | PASS - no visible change in normal use |

Re-checked after the design: PASS.

## Structure

- `src/common/salmenuloop.h` - the pure rules: which message ends a menu loop, the thread's depth and the deferred deletes
- `src/saltests/menuloop540_tests.inc`, `src/saltests/saltests.cpp` - their checks
- `src/menu.h`, `src/menu1.cpp` - the thread's state, `CMenuLoopScope`, `SalDestroyMenuBar`, `SalDestroyMenuPopup`, `SalMenuLoopRequestEnd`, replay of the postponed message, the close notice to menus of other threads
- `src/menu2.cpp` - `Track`, `TrackInternal`, `DoDispatchMessage`
- `src/menubar.cpp` - `EnterMenuInternal`, `TrackHotIndex`, `IsMenuBarMessageEx`, `WindowProc`, `DrawItem`
- `src/plugins3.cpp`, `src/finddlg1.cpp` - destroy through the new functions; Find's own close request waits for the menu
- `specs/540-menu-bar-close-crash/probe/` - the probe and its results

## Complexity Tracking

None.
