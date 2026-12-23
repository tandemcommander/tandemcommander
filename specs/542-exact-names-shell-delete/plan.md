# Implementation Plan: Names ending with a dot or a space act on exactly the chosen item

**Branch**: `542-exact-names-shell-delete` | **Date**: 2026-12-23 | **Spec**: [spec.md](spec.md)

## Summary

Three parts, one feature. (A) What the shell gets: a drag, and Copy / Cut in the Find window, carry the program's own
list of exact paths when a name in the selection is altered; everything that can only go through the shell's parser, or
through another program's command line, is refused with one message; the two functions that build shell objects refuse
an altered name themselves (fail closed). (B) Items the user agreed to delete permanently go to the program's own
delete through a small script builder used by the panel and the Find window; a folder the shell cannot recycle because
of a name inside is recognised and set aside. (C) The worker's name check covers new names only; a file with an altered
name is touched only when the drive returns exactly that name.

Maintainer decisions followed: the item is done whole, never split (binding). The decision on the numbers of attempts
and reviews is about the procedure.

## Technical Context

**Language/Version**: C++20, MSVC v143, MSBuild
**Primary Dependencies**: Win32 / shell only; nothing new
**Testing**: `saltests` for the pure rules; a GUI probe in Windows Sandbox before and after; `tools/regression` groups copy, move, delete, browse
**Target Platform**: Windows 11 x64
**Constraints**: plug-in interface, stored data and `PRIVACY.md` unchanged; one new text, one changed text
**Performance**: the check for altered names inside folders is limited to 200,000 entries and 5 seconds per delete; copying ordinary names costs nothing more

## Constitution Check

| Principle | Result |
|---|---|
| I Build reproducibility | PASS - one source file and one header added |
| II Backward compatibility | PASS - nothing stored changes; ordinary names behave as before |
| III Incremental modernization | PASS - the existing worker, script and shell classes are used |
| IV Windows commitment | PASS |
| V Plug-in architecture | PASS - interface unchanged |
| VI UI consistency | PASS - existing dialogs; one new message box |

Re-checked after the design: PASS.

## Structure

- `src/common/salexactpath.h` - `SalExactPathPlainPart` (the plain rest of an exact path); used by the drop readers
- `src/common/salshdelete.h` - the rule "failed because of a name inside"
- `src/saldelscript.h`, `src/saldelscript.cpp` - the script of a permanent delete for a list of full paths
- `src/salshdelete.h/.cpp` - the check for altered names inside folders, the silent operation, hand-over of the agreed items
- `src/shellib.cpp/.h` - guards of `CreateItemIdList` / `GetShellFolder`; the exact data object; the drop readers; `OpenFolderAndFocusItem`
- `src/shellsup.cpp` - drag, menu, Properties, `ExecuteAssociation`; `ShowShellNameRefused`
- `src/finddlg2.cpp` - drag, Copy / Cut, menu, Properties, delete
- `src/fileswn8.cpp` (panel delete), `src/fileswn5.cpp` (external viewer / editor), `src/fileswn6.cpp` (script flags)
- `src/worker.cpp` - copy, move, delete of a file; `src/dialogs.cpp` - the progress dialog with a parent in its own thread
- `src/lang/texts.rc2`, `src/texts.rh2`, `translations/`
- `src/saltests/exact542_tests.inc`; `tools/regression/known-failures.json`, `README.md`; the manual's delete page
- `specs/542-exact-names-shell-delete/probe/` - measuring program and the sandbox probe

## Complexity Tracking

None.
