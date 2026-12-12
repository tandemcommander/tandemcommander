# Implementation Plan: A long text in a core dialog field or list edit is refused, never cut

**Branch**: `468-refuse-long-field-text` | **Date**: 2026-12-12 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/468-refuse-long-field-text/spec.md`

## Summary

Two generic core readers stop shortening text that does not fit its UTF-8 buffer:

1. `CTransferInfo::EditLine(int, char*, DWORD, BOOL)` (winlib, `INSIDE_SALAMANDER`): the wide text
   is measured whole (`SalWTextFitsU8`); a text that does not fit is refused - a WinLib message
   ("The text is too long. Please shorten it.", `IDS_TEXTTOOLONG` passed in through
   `SetWinLibStrings`), `ErrorOn(ctrlID)`, the caller's buffer left as it was. This is the last guard.
2. Every core dialog / configuration page that reads such a field in `Transfer` without a whole-text
   check gets one in `Validate` (`DlgItemTextFitsU8`, which gains a message parameter - path
   `IDS_TOOLONGPATH` by default, `IDS_TEXTTOOLONG` for other texts): Network password dialog (user,
   password), Pack (target), Copy/Move More (name mask, always stored), Command Shell page (program,
   arguments), Main Window page (title bar prefix), the Shell Extensions page (submenu name; the page
   is not in the Configuration at HEAD, fixed for consistency).
3. `CEditListBox` (in-place edit of every core edit list box): `OnSaveEdit` measures the edit's text
   whole against the owner's `MAX_PATH` buffer; a text that does not fit is not handed to the owner;
   the edit stays open; a posted message shows the message (path text for list boxes flagged
   `ELB_PATHITEMS`: Find's ignore list, the archiver auto-configuration drive list) and gives the
   focus back to the edit when it is visible. Enter, Tab, a click elsewhere in the list and the focus
   leaving the edit all keep the edit open while refused; Esc discards as before.

Maintainer decisions followed: none (the item has none).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: Win32 (USER32 edit / list box / dialog), the project's winlib
**Storage**: N/A (no change to what is stored or where)
**Testing**: `saltests` (unchanged rules reused: `SalWTextFitsU8`), GUI probe on the hidden desktop
`specs/468-refuse-long-field-text/probe/ft468_probe.ps1` (derived from 465's `wt_probe.ps1`)
**Target Platform**: Windows 11 x64
**Project Type**: desktop-app
**Performance Goals**: N/A (one measure of a field on OK / on leaving an edit)
**Constraints**: no new UI string (existing `IDS_TOOLONGPATH`, `IDS_TEXTTOOLONG`); plug-in ABI
untouched; translator / tserver (built without `INSIDE_SALAMANDER`) unchanged
**Scale/Scope**: winlib (2 functions), `edtlbwnd.cpp/.h`, `salamdr1.cpp`, 6 dialog `Validate`s,
`DlgItemTextFitsU8`, two edit-list-box creators (flag)

## Constitution Check

- I Build reproducibility: no new dependency; build unchanged. PASS
- II Backward compatibility: texts that fit behave exactly as before; stored data unchanged; plug-in
  interface untouched. PASS
- III Incremental modernization: local changes in the existing readers. PASS
- IV Windows commitment: Win32 only. PASS
- V Plug-in architecture preservation: no change under `src/plugins/`. PASS
- VI UI consistency: the existing "too long" messages of 251 / 465; no new dialog, no new string. PASS

## Project Structure

### Documentation (this feature)

```text
specs/468-refuse-long-field-text/
├── spec.md
├── plan.md
├── research.md
├── quickstart.md
├── contracts/refusal.md
├── fix-log.md
├── probe/ft468_probe.ps1 (+ results)
└── tasks.md
```

### Source Code (repository root)

```text
src/common/winlib.h, winlib.cpp     EditLine(char*) whole or refused; WLS_TEXT_TOO_LONG string
src/salamdr1.cpp                    SetWinLibStrings(..., LoadStr(IDS_TEXTTOOLONG))
src/dialogs.h, dialogs3.cpp         DlgItemTextFitsU8 message parameter; Pack / Copy-Move More /
                                    Enter Password Validate
src/dialogs4.cpp                    Command Shell page Validate
src/dialogs5.cpp                    Main Window page Validate
src/dialogse.cpp                    Shell Extensions page Validate
src/edtlbwnd.h, edtlbwnd.cpp        in-place edit refusal; ELB_PATHITEMS
src/finddlg2.cpp, src/packac.cpp    ELB_PATHITEMS on the path lists
```

**Structure Decision**: the existing core sources; no new file except the probe.

## Complexity Tracking

None.
