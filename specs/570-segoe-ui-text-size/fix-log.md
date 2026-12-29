# Fix log - 570-segoe-ui-text-size

## Before (main, 3696ac7a0)

- `grep` over the templates: 116 in `src/lang/lang.rc`, 2 in `src/salamand.rc`, about 140 in the shipped plug-ins, all `FONT 8, "MS Shell Dlg"` with
  `DS_FIXEDSYS` = Tahoma 8. Stock fonts: `sheets.cpp`, `gui.cpp` (2), `themes_darkmenu.h`, `codeview` / `mdview` / `gitclient` dark menu, `ftp/fs1.cpp`,
  `renamer/rendlg.cpp`, `pictview/render1.cpp` (2).
- Windows Sandbox (`probe/sbx570.ps1`, `probe/textsize570_in.ps1`, `probe/result_windows_text_size.txt`): research R1.
- Texts that do not fit in Segoe UI: research R5. Sizes of the dialogs: research R3.

## Analyze

No CRITICAL or HIGH finding; one MEDIUM (story 3 cannot be tried on a real archive) went into the assumptions of the spec.
