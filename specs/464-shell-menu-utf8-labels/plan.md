# Implementation Plan: Whole menu labels and readable UI text under the UTF-8 code page

**Branch**: `464-shell-menu-utf8-labels` | **Date**: 2026-12-11 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/464-shell-menu-utf8-labels/spec.md`

## Summary

GitHub #40: under the ANSI code page 65001 the shell items copied into the program's menus lose one character
per accented letter, because `GetMenuItemInfoA` returns at most as many bytes as the text has UTF-16 units
(measured). The reporter's second symptom - wrong letters in the main menu - is the program's own text drawn with
A GDI functions, which decode with a code page of their own once the setting changes (measured in Windows
Sandbox). The fix:

1. **Menu text reads go wide**: `CMenuPopup::LoadFromHandle` (all shell / drive / New / Find / archive menus and
   the FTP plug-in's menus), `ShellAction`'s "open"/"explore" copy, the system menu labels (`mainwnd2.cpp`),
   CodeView / MDView Dark menus (`darkmenu.cpp`, ported to wide like gitclient's).
2. **The program's text is drawn wide**: every core site that draws or measures UI text with an A GDI function
   converts it (strict UTF-8 first where the text is mixed, as today; otherwise the display decoding of the
   code page, R5) and calls the W function - 66 sites classified in `evidence/gdi-sites.md` (45 UTF-8-first
   fallbacks, 21 code-page texts), plus 5 sites that cut by byte offsets (R4 / NEEDS-CARE) and the 4 sites that
   measure UTF-8 names with A as their main path (existing defects found by the classification).
3. **Display decoding rule** (`SalAcpToWDisplay*`, contract `contracts/display-decoding.md`): CP_ACP everywhere
   except under 65001, where bytes that are not valid UTF-8 decode with the system locale's legacy code page -
   "©" (0xA9 compiled on the build machine) shows as "©", not U+FFFD. Used also by `SalSetWindowTextU8`'s
   fallback (only under 65001) and `SalLegacyToU8Alloc` (Plugins Manager).
4. **Small fixes on the way**: LoadStr's end-of-buffer reload test (core, diskmap, undelete); producers that
   join code-page and UTF-8 text before drawing (`PrintDiskSize(..., u8)`, `IDS_INVALID_DATEORTIME`, the
   auto-install wait text) emit UTF-8; wide literals for the copyright in `logo.cpp`, `plugins2.cpp`, PictView.

The item has no maintainer decisions. No UI strings change; no translations; no stored data changes; no plug-in
interface change (`LAST_VERSION_OF_SALAMANDER` stays 111).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143, non-UNICODE core (A = default spellings)
**Primary Dependencies**: Win32 (user32, gdi32), the core's `src/common` helpers (`salunicode`, `winlib`)
**Storage**: none changed
**Testing**: `saltests` (pure rules: display decoding with given code pages, LoadStr reload rule, byte↔unit
mapping); GUI probes on the hidden desktop (PrintWindow + Windows OCR + pixel comparison, per-process
`activeCodePage` manifest copies); Windows Sandbox probe with the system-wide setting and the switched states
**Target Platform**: Windows 11 x64
**Project Type**: desktop application + plug-ins
**Performance Goals**: no visible change (short texts converted per paint, as the UTF-8 branches already do)
**Constraints**: pixel-identical output under ACP 1250 for code-page text (CP_ACP = the fonts' charset code
page); never cut a label (no fixed buffer for menu text); display decoding never stored as a name
**Scale/Scope**: ~25 core files, 3 plug-ins (codeview, mdview, pictview) + 2 LoadStr copies (diskmap,
undelete), `src/common/salunicode.*`, `winlib.cpp`, a new core header `src/salacpdraw.h`

## Constitution Check

| Principle | Check |
|---|---|
| I Build reproducibility | no new dependency; probes and Sandbox scripts in `specs/464-*/probe/` |
| II Backward compatibility (0.1.0) | plug-in ABI untouched; `CMenuItem` text from a Windows menu becomes UTF-8 - the menu's drawing and key matching already accept UTF-8 (010, 236, 237, 256); no stored format changes |
| III Incremental modernization | A → W at the drawing sites, the established pattern (010, 041, 063) |
| IV Windows commitment | Win32 only |
| V Plug-in architecture | plug-ins' text contracts unchanged; the core decodes their code-page text as before (identical except under 65001) |
| VI UI consistency | output identical under 1250 / 1252 / 932; under 65001 and the switched states equal to 1250 |

Gate: pass. Post-design re-check: pass (no new violations).

## Project Structure

### Documentation (this feature)

```text
specs/464-shell-menu-utf8-labels/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md, tasks.md
├── contracts/display-decoding.md
├── evidence/ (before captures, api-truth-table.md, gdi-sites.md)
├── probe/ (explore/ = the measurement scripts of step 3, probe464.ps1, sbx464.ps1, results)
└── fix-log.md, closing-report.md
```

### Source Code

```text
src/common/salunicode.h/.cpp     SalAcpToWDisplayCp / SalAcpToWDisplay / Alloc / SalLegacyAnsiCodePage;
                                 SalLegacyToU8Alloc fallback
src/common/salloadstr.h (new)    SalLoadStrMayBeCut (pure, header-only: core + plug-ins)
src/common/winlib.cpp            SalSetWindowTextU8 fallback under 65001
src/salacpdraw.h (new)           SalDrawTextAcp, SalTextOutAcp, SalExtTextOutAcp, SalGetTextExtentPoint32Acp
src/menu2.cpp                    LoadFromHandle wide read
src/shellsup.cpp                 ShellAction wide copy
src/mainwnd2.cpp                 system menu labels wide
src/menu1.cpp menu3.cpp menubar.cpp toolbar2/3/4.cpp dialogs3.cpp editwnd.cpp edtlbwnd.cpp finddlg1/2.cpp
src/msgbox.cpp stswnd.cpp fileswn0/4/5/9.cpp filesmap.cpp filesbx1/2.cpp gui.cpp pack3.cpp logo.cpp
src/salamdr2.cpp salamdr4.cpp mainwnd1.cpp plugins2.cpp src/common/sheets.cpp   drawing sites
src/plugins/codeview/darkmenu.cpp, src/plugins/mdview/darkmenu.cpp   wide port
src/plugins/pictview/dialogs.cpp  About copyright wide
src/plugins/diskmap/DiskMapPlugin/DiskMapPlugin.cpp, src/plugins/undelete/library/miscstr.cpp   LoadStr rule
src/tests (saltests)             checks of the pure rules
```

**Structure Decision**: core + the named plug-ins; pure rules in `src/common` with `saltests` checks.

## Design notes

- **LoadFromHandle**: per item `GetMenuItemInfoW` with `MIIM_FTYPE | MIIM_STATE | ... | MIIM_STRING`,
  `dwTypeData = NULL` → `cch` = length; for a string item allocate `cch + 1` WCHARs, read again
  (`MIIM_STRING` only), `SalWToU8Alloc`, `SetText`. A failed second read or conversion → empty label (the item
  stays; as a failed read before). `MENUITEMINFOW` is used directly (the local `MENUITEMINFOA_NEW` copy goes).
  `hbmpItem` / bitmaps as before.
- **ShellAction copy**: `MENUITEMINFOW`, length query, heap buffer, `InsertMenuItemW` with the same mask.
- **CodeView / MDView**: `std::wstring` text; `GetMenuItemInfoW` with a length query (no 200 cap); set
  owner-draw with `SetMenuItemInfoW`; `GetTextExtentPoint32W` / `DrawTextW`; `WM_MENUCHAR`: the typed
  character to UTF-16 (`IsWindowUnicode` ? as is : `MultiByteToWideChar(CP_ACP)` of the byte), compared with
  `CharUpperW` to the letter after the first single '&'.
- **Drawing sites**: the fallback branch after a failed strict UTF-8 conversion calls the `...Acp` wrapper
  instead of the A function; code-page-only sites call the wrapper directly; "read W" sites read the window text
  with `GetWindowTextW` and draw W. Measure and draw of one text are changed together.
- **NEEDS-CARE**: `msgbox.cpp` - the body always takes the wide route (strict UTF-8, else display decoding);
  the A wrap (`DuplicateStrAndInsertEOLs`) goes; the check box / hint are measured with the display decoding
  (they are shown by `SetDlgItemTextA`, i.e. CP_ACP), the URL UTF-8 first (shown by `SalSetDlgItemTextU8`).
  `salamdr4.cpp` `CTruncatedString` - code-page text is converted to UTF-8 once (offsets recomputed) and the
  existing wide branch does the cutting. `fileswn4.cpp` `SplitText` / `TruncateSringToFitWidth` - measure the
  UTF-16 form and map unit indices back to UTF-8 byte offsets (pure mapping helper with checks).
  `fileswn5.cpp:2860` - measure the wide text. `logo.cpp` - `PaintText` wide (status texts via display
  decoding; copyright as wide literals). `stswnd.cpp` A branches are reachable only when memory runs out
  (lenient conversion): left as they are, recorded.
- **Copyright**: `L"" VERSINFO_COPYRIGHT_*` wide literals where the core / PictView set it on a window;
  `plugins2.cpp` default plug-in data: the "©" as the UTF-8 escape if `AddPlugin` takes UTF-8, else through
  `SalLegacyToU8Alloc`; plug-in About boxes through `SalMessageBox` are fixed by the message box's display
  decoding (no change in 40 plug-ins).

## Testing strategy (maintainer's request: several independent rounds)

1. `saltests` (and a UTF-8-manifest copy of `saltests.exe`).
2. Probe 1 (host): OCR + pixel equality of the plain exe and its `UTF-8` / `ja-JP` / `en-US` manifest copies;
   negative control on the build of `d1350ae3`.
3. Probe 2 (Windows Sandbox, Release): states R / M1 / M2 / U / M3 (+ 1252) compared with R; negative control on
   the 0.5.0 Release.
4. Independent test agents (separately briefed): one re-runs the probes and tries to break the fix with own
   scenarios (long labels, emoji / CJK shell items, plug-in menus, Dark theme, the viewers); one reviews the code
   refute-first (step 7 of the run), repeated after fixes until no MUST finding is left.
5. Person check line in the release checklist (a real machine with the system-wide setting).

## Complexity Tracking

None.
