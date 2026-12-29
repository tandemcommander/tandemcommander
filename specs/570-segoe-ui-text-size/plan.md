# Implementation Plan: One modern font, Segoe UI, everywhere, following the Windows text size

**Branch**: `570-segoe-ui-text-size` | **Date**: 2026-12-29 | **Spec**: [spec.md](spec.md)

## Summary

1. One rule in a header without Windows calls (`src/common/saluitext.h`) and its use (`src/common/saluifont.h`): the size comes from the fonts of Windows, at
   most 150 %; a dialog that would not fit its monitor gets a smaller text ([contract](contracts/ui-font.md)).
2. All templates of the core, the shipped plug-ins and the self-extractors say Segoe UI 9; the three places that create dialogs (core winlib, winliblt,
   `saltextu8.h`), the property sheets and the direct calls of plug-ins use the rule.
3. Texts drawn by the code: stock fonts and old faces go; the limit holds for menus, panels, bars, tooltips.
4. `fit.py` measures Segoe UI 7 to 13 points; English layouts corrected, translations laid out again.
5. `tools/check_ui_fonts.py` in the build.

**Decisions of the item followed** (all binding): every place, also self-drawn texts; no setting for the old font; the Windows text size for everything;
maximum 150 %; the same maximum for menus and panels; both self-extractors; a change while running shows at once in the main window, in a dialog when it is opened next.

## Technical Context

**Language/Version**: C++20 (MSVC v143), C for the 7-Zip stub, Python 3 standard library
**Primary Dependencies**: none new
**Storage**: nothing new
**Testing**: `saltests` (`uifont570_tests.inc`), `tools/test_translate_fit.py`, `tools/test_check_ui_fonts.py`, probes on the hidden desktop, Windows Sandbox
**Target Platform**: Windows 11 x64
**Project Type**: desktop application with plug-ins
**Performance Goals**: opening a dialog not noticeably slower (under 5 ms more)
**Constraints**: plug-in interface unchanged; no code copied where a header serves
**Scale/Scope**: about 270 shipped dialogs, 12 languages, 17 plug-ins with dialogs

## Constitution Check

| Principle | |
|---|---|
| I. Build reproducibility | no new tool; the measurement uses fonts of Windows like before |
| II. Backward compatibility | no stored value changes; stored window sizes are raised to what the content needs; plug-ins of others keep their fonts |
| III. Incremental modernization | one header, three creation points; no framework |
| IV. Windows | documented functions; the property sheet as Microsoft's own library does it |
| V. Plug-in architecture | interface unchanged |
| VI. UI consistency | the aim of the feature; both themes |

No violation; the same after the design.

## Project Structure

```text
src/common/saluitext.h, saluifont.h      the rule and its use; src/saltests/uifont570_tests.inc
src/common/winlib.cpp, sheets.cpp, saltextu8.h; src/plugins/shared/winliblt.cpp
src/saldpi.cpp, gui.cpp, logo.cpp, common/themes_darkmenu.h, further places with pixel sizes
src/lang/lang.rc*, src/salamand.rc, src/plugins/*/lang/lang.rc*, diskmap resources
src/plugins/{ftp,renamer,pictview,regedt,codeview,mdview,gitclient,dbviewer,diskmap,filecomp,portables,sftp,zip}
src/plugins/zip/selfextr, src/sfx7zip
tools/translate/fit.py, tools/test_translate_fit.py, tools/check_ui_fonts.py (+ test), build.cmd
translations/<language>/*.slt
```
