# Implementation Plan: No Help buttons and commands without a manual

**Branch**: `548-remove-help-buttons` | **Date**: 2026-12-24 | **Spec**: [spec.md](spec.md)

## Summary

The Help buttons are taken out of the dialog templates of the core and of all plug-ins and the rest of their row is placed by one
rule; the sheet flags, message box flags, menu entries, links, accelerators, stored tool bar buttons, the Shift+F1 mode of the main
window and every call that opens the manual go with them. The two help services of the plug-in interface stay: they open the help file
a plug-in brought along and otherwise answer FALSE without a box. A new check of the build refuses all of it. All dialogs of all
modules and languages are compared before and after from the compiled language modules, and the running program is driven by a probe.

Maintainer decisions followed: nothing that leads to the manual is shown, in the whole program with its plug-ins (switched-off ones
too); one feature, not split.

## Technical Context

**Language/Version**: C++20 (MSVC v143), WinAPI only; Python for the check and the comparison
**Primary Dependencies**: none
**Storage**: the stored tool bars are read as before; the two removed buttons are skipped (N/A otherwise)
**Testing**: `tools/check_help_ways.py` with its test, `probe/dlgdiff548.py` (compiled dialogs before / after), `probe/help548_probe.ps1` (hidden desktop), saltests
**Target Platform**: Windows 11+
**Constraints**: plug-in interface unchanged (no method, constant or meaning removed); `.slt` refresh of every touched module
**Scale/Scope**: 107 dialogs in 15 modules, 6 property sheets, 12 message boxes, 9 languages

## Constitution Check

- I Build reproducibility: a check in Python, which the build needs already. PASS
- II Backward compatibility: older plug-ins, stored tool bars and identifiers keep working. PASS
- III Incremental modernization: dead code of the help mode is removed with its only entry. PASS
- IV Windows commitment: PASS
- V Plug-in architecture preservation: vtables, constants and structures unchanged. PASS
- VI UI consistency: one placement rule, both themes, all languages compared. PASS

After the design: the same.

## Project Structure

```text
src/lang/lang.rc, src/lang/texts.rc2, src/plugins/*/lang/*   templates, menus and texts
src/*.cpp, src/common/{winlib,sheets}.*                      callers, layouts, help mode
src/zip.cpp, src/mainwnd3.cpp                                the services for plug-ins
src/plugins/*/                                               callers, sheets, layouts, menus
tools/check_help_ways.py, tools/test_check_help_ways.py, build.cmd
translations/                                                two-stage refresh
specs/548-remove-help-buttons/{places.md,probe/}
```

**Structure Decision**: changes stay at the places found; one new tool for the build.
