# Implementation Plan: Change Directory shows "Send path directly to plugin" only where it works

**Branch**: `547-chdir-hide-plugin-option` | **Date**: 2026-12-24 | **Spec**: [spec.md](spec.md)

## Summary

When the active panel shows no plug-in's file system, the dialog hides (and keeps disabled) the check box at its start, moves OK, Cancel and Help up by
the height of the row and gets lower by as much. In a plug-in's panel nothing changes. The caller asks the active panel every time the dialog opens.

Maintainer decisions followed: hidden where it does nothing, shown only for a plug-in's file system, never disabled in its place; one feature, not split.

## Technical Context

**Language/Version**: C++20 (MSVC v143), WinAPI only
**Primary Dependencies**: none
**Storage**: N/A
**Testing**: `probe/chdir547_probe.ps1` on the hidden desktop (100 %, nine languages, both themes, behaviour); the same with the dialog's font of 150 % and 200 %; one row that needs a system policy in Windows Sandbox
**Target Platform**: Windows 11+
**Constraints**: no change of `lang.rc` (no `.slt` refresh), no registry change, no plug-in interface change
**Scale/Scope**: one dialog, one caller

## Constitution Check

- I Build reproducibility: no dependency. PASS
- II Backward compatibility: the option works as before where it worked. PASS
- III, IV, V: WinAPI only, no interface change. PASS
- VI UI consistency: the dialog keeps its own spacing; both themes and all languages measured. PASS

After the design: the same.

## Project Structure

```text
src/dialogs.h, src/dialogs3.cpp   CChangeDirDlg: SetSendDirectlyToPlugin, the row removed in WM_INITDIALOG
src/fileswn3.cpp                  CFilesWindow::ChangeDir: the active panel is asked at every opening
help/src/hh/salamand/dlgboxes_chdir.htm
specs/547-chdir-hide-plugin-option/probe/
```

**Structure Decision**: changes stay in the dialog and its only caller.
