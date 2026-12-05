---
title: Browse for folder: old light tree dialog, garbled title; cut hint link
type: bug
status: in-progress
severity: 4
area: panels-ui
source: manual
who: agent
created: 2026-12-05
updated: 2026-12-05
verified: 2026-12-05 c9571a26
effort: M
feature: 453
related: [check-the-plug-in-folder-picker-with-a-long-target-network, confirm-a-network-location-with-a-long-target-is-refused-in]
depends-on: []
reason: -
---

# Browse for folder: old light tree dialog, garbled title; cut hint link

## Problem

Every *Browse* for a folder in the program (Change Directory Shift+F7 -> the folder button ->
*Browse* Ctrl+B, the Change Drive menu's network entry, Find, the User Menu editor, the drive
settings, the archive update dialog, the plug-ins through `GetTargetDirectory` /
`SplBrowseForFolderU8`) opens the old `SHBrowseForFolder` tree dialog. It is a small non-resizable
tree without an address bar, search, navigation pane or the folder list of the standard Windows
dialogs, and it stays light in the Dark theme. Opened from a dialog with a non-ASCII caption, its
title is mojibake (Czech: "ZmÄ›nit adresÃ¡Å™" instead of "Změnit adresář"). In the Change
Directory dialog the dotted "path hints" hyperlink under the path field is cut in Czech
("nápověda k") and is not needed.

## Evidence

At 17f56a6b, by reading (maintainer screenshots `attachments/01-change-directory.png` and
`attachments/02-browse-title.png`; the wanted look `attachments/03-modern-dialog.png`):

- `src/salamdr3.cpp:4548-4550` `InvokeDirectoryMenuCommand` case `DIRECTORY_COMMAND_BROWSE`: the
  caption is read with `SalGetWindowTextU8` (UTF-8) and passed as the title to
  `GetTargetDirectory`.
- `src/shellib.cpp:2498` `DirectoryBrowse` (`BFFM_INITIALIZED`): `SetWindowText(hwnd, Title)` - the
  A call shows the UTF-8 bytes in the code page = the garbled title. `BFFM_SETSELECTION` (line
  2510) also passes the UTF-8 `InitDir` to the A message (an accented start folder is not
  selected).
- `src/shellib.cpp:2530-2588` `GetTargetDirectoryAux`: `SHBrowseForFolder` with
  `BIF_RETURNONLYFSDIRS` only (old-style dialog, not themed by the program).
- `src/plugins/shared/splfiledlg.h:509-564` `SplBrowseForFolderU8`: the same old dialog for the
  plug-ins (PictView, UnCAB, Undelete).
- `src/dialogs3.cpp:1279-1281` `CChangeDirDlg::DialogProc` `WM_INITDIALOG` creates the
  `CHyperLink` on `IDC_CHANGEDIR_HINT` with `IDS_CHANGEDIR_HINT`; `src/lang/lang.rc:1073`
  `RTEXT "path hints",IDC_CHANGEDIR_HINT,186,33,36,8` (36 dialog units - the Czech text is cut);
  `src/lang/texts.rc2:1678` `IDS_CHANGEDIR_HINT`.

## Expected

- Every folder picker of the core and of the plug-ins' shared helper is the modern Windows folder
  picker (the common item dialog, `IFileOpenDialog` with `FOS_PICKFOLDERS`): address bar,
  navigation pane, search, resizable, following the Windows theme like the standard Open dialog.
- It opens in the folder the caller gives (the nearest existing parent when that folder is gone,
  nothing when the text is not a local or UNC path), its title is correct for any language.
- The picked folder is returned as UTF-8 exactly as before: only file-system folders, NetHood
  folder shortcuts resolved, a path that does not fit the caller's buffer refused with
  `IDS_TOOLONGPATH` (feature 286), never cut; plug-ins get the code-page form as before (069).
- The Change Directory dialog has no hint hyperlink; `IDS_CHANGEDIR_HINT` and the control are gone
  and the translations are refreshed.

## Decisions

- Replace the folder picker completely with the modern standard Windows folder picker (like the Open dialog of other programs, attachments/03-modern-dialog.png) - the old tree dialog is light in Dark mode and shows a garbled title (2026-12-05)
- Remove the clickable "path hints" hyperlink of the Change Directory dialog entirely - it is not needed and its text is cut (2026-12-05)

## Approach

One header-only picker in `src/common/` (usable by the core and by the plug-ins' `splfiledlg.h`)
with the pure part - which start folder to use - checked by `saltests`. The comment text above the
old tree has no place in the modern dialog (ignored; the parameter stays for the plug-in ABI).
Keep `GetTargetDirectory`'s and `SplBrowseForFolderU8`'s signatures (plug-in ABI append-only).

## Notes

Separate programs with their own old picker (the installer `src/setup/instwiz.c`, the translator
`src/translator/`, the ZIP self-extractor `src/plugins/zip/selfextr/`) are outside this item. The
dialog follows the Windows app theme; whether it can follow the program's own Dark setting when
Windows is light is not verified.

## Log

- 2026-12-05 — created (source manual)
- 2026-12-05 — added to Decisions
- 2026-12-05 — set related=check-the-plug-in-folder-picker-with-a-long-target-network,confirm-a-network-location-with-a-long-target-is-refused-in
- 2026-12-05 — attached 01-change-directory.png (25.7 KB)
- 2026-12-05 — attached 02-browse-title.png (14.6 KB)
- 2026-12-05 — attached 03-modern-dialog.png (112.1 KB)
- 2026-12-05 — set title=Browse for folder: old light tree dialog, garbled title; cut hint link
- 2026-12-05 — moved to Next position 1
- 2026-12-05 — verified at c9571a26: reproduced at c9571a26 by probe mfp453 (hidden desktop): Czech picker title mojibake, old SHBrowseForFolder tree, hint control 457 present
- 2026-12-05 — run started, feature 453
