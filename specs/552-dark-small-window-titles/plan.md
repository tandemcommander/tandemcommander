# Implementation Plan: Dark title bar on every window of the program

**Branch**: `552-dark-small-window-titles` | **Date**: 2026-12-26 | **Spec**: [spec.md](spec.md)

## Summary

The wait window asks for the dark title bar as every other window does, right after it is created and before it is shown. The other places the audit found
(PictView's scan progress dialog, the main window after an import at the start, the frame of the window of a running archiver) are corrected. Windows that take part in
the theming are remembered, so a theme switch reaches their title bars and the open modeless dialogs. A build check refuses a new titled window without it.

Maintainer decisions followed: none recorded in the item.

## Technical Context

**Language/Version**: C++20 (MSVC v143), WinAPI only; Python for the check; nothing stored, no new text, no new dependency
**Testing**: `probe/titles552.ps1` on the hidden desktop with portable copies (before / after, Dark / Default), `tools/test_check_dark_titles.py`, `saltests`
**Target Platform**: Windows 11+ (the title bar follows the attribute at once)
**Constraints**: the Default theme stays a no-op to look at; the plug-in interface is unchanged (no new service, no new meaning of an old one)
**Scale/Scope**: about 10 sources of the core and plug-ins, one tool with tests

## Constitution Check

I build: one more check in `build.cmd`, no new input. II compatibility: nothing stored; older plug-ins load and look as before. III: no rewrite. IV: documented DWM
attribute, already used. V: interface version unchanged. VI: consistency is the aim. All PASS, also after the design.

## Structure

- `src/dialogs3.cpp`: `CWaitWindow::Create` -> `ThemeApplyToTopLevel` (US1)
- `src/plugins/pictview/wiawrap.cpp`: `CProgressDlg::DialogProc` themed as the raw dialogs of ZIP / UnCAB (US2)
- `src/salamdr1.cpp`: the early read of theme and icon set in one function, called again when the configuration to load is known (US2)
- `src/pack3.cpp`: `CExecuteWindow` draws its frame in Dark (US2)
- `src/themes.cpp`, `src/themes.h`: windows that take part are marked; `ThemeSyncOpenWindows` after a switch (US3)
- `src/dialogs2.cpp`, `src/plugins/shared/winliblt.cpp`: a dialog re-themes itself on the registered message (US3)
- `tools/check_dark_titles.py`, `tools/test_check_dark_titles.py`, `build.cmd` (FR-008)
- `audit.md` (FR-007)
