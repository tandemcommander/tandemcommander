# Fix log - 464-shell-menu-utf8-labels

Backlog item `polozky-v-kontextove-nabidce-jsou-orezane` (GitHub #40). HEAD0 = `d1350ae3` (main).
Maintainer's request for this run (session 2026-12-11, Czech): maximum care - independent analysis agents
first, then the fix, then several independent test and review iterations from different sides, Windows
Sandbox with the system-wide UTF-8 setting and other code pages; the reporter's comment of 2026-12-11 is part
of the work.

## Measurements before (d1350ae3)

Builds: Debug x64 `build.cmd full` of d1350ae3 (copy `%TEMP%\tc40_base`; `tandemcommander_u8.exe` = the same
exe with `<activeCodePage>UTF-8</activeCodePage>` merged into its manifest by mt.exe), and the 0.5.0 Release
x64 tree (copy `%TEMP%\tc40_base_rel`; the Sandbox has no debug CRT). Czech language module.
Script: `probe/explore/explore40.ps1` (PrintWindow captures of the main window, the panel context menu
CM_CONTEXTMENU 858 on a file, the folder shell menu CM_DIRMENU 924, the eight main-menu popups CM_MENU 857 +
arrows; `-Twice` = CM_EXIT and a second start; `-WaitFile` = capture again after a signal file); in the Sandbox
through `probe/explore/sbx_explore.ps1` (`wsb start`, `wsb connect` on the hidden desktop, `wsb share`,
`wsb exec -r ExistingLogin`). Selected captures: `evidence/before/`.

| # | Environment | Shell items | Main menu | Panel header | Bottom bar |
|---|---|---|---|---|---|
| 1 | host, hidden desktop, ACP 1250 | whole | whole | whole | whole |
| 2 | host, per-process ACP 65001 (manifest copy) | cut: "Otevř", "Otevřít v Termin", "Kopírova", "Nov", "Přesunout na OneDriv" | whole | garbled "NĂˇzev", "PĹ™Ă­pona", "ÄŚas" | whole |
| 3 | Sandbox, system-wide 65001 (registry Nls\CodePage ACP/OEMCP/MACCP + in-sandbox restart), fresh config / lived-in config / two starts with a config saved under 65001 | cut: "Otevřít v progr", "Přidat k oblíben", "Kopírovat jako cest", "Přejmenova" (= the reporter's quotes) | whole | whole | whole |
| 4 | Sandbox, the program running, registry switched to 65001, Windows not restarted | wrong letters "Otevoít v programu", "Udilit poístup" | "Poíkazy", "Zmìnit jednotku", "Poejít", "Seoadit podle" | "Poípona", "Èas" | "Poejmenovat", "VytvooitAdr" |
| 4b | the same, the program started again (not restarted Windows) | cut as row 3 | whole | whole | whole |

- Sandbox facts (`nlsinfo.ps1`): system-wide 65001 → ACP 65001, OEMCP 65001, LOCALE_IDEFAULTANSICODEPAGE 1250,
  OEM 852, cs-CZ. Host: 1250 / 852.
- Row 4 is the reporter's second symptom ("after restarting the program even the main menu shows � for the
  accented letters"): wrong letters in every A-drawn own text; wide-drawn names (file names, tooltips) right.
- The host per-process manifest is NOT equivalent to the system-wide setting for GDI (row 2 header vs row 3).
- Not reproduced in any state: U+FFFD in the main menu built from the language module (the reporter's exact
  sequence of restarts is unknown; row 4 is the closest).

## Independent analysis (three agents, 2026-12-11)

1. **Win32 truth table** (agent C, test program built with 11 manifests; `evidence/api-truth-table.md`):
   - `LoadStringA` under 65001: whole UTF-8, returns the byte count, NUL right; a buffer too small cuts at a
     whole character and does not fill the buffer.
   - `GetMenuItemInfoA` (MIIM_STRING / MIIM_TYPE) and `GetMenuStringA`: under 65001 and 932 at most
     min(cch-1, UTF-16 length) bytes, whatever the buffer; the NULL length query returns the UTF-16 count.
   - `InsertMenuItemA` / `SetMenuItemInfoA` / `ModifyMenuA` / `AppendMenuA` with ACP text: whole.
   - `GetWindowTextA` / `WM_GETTEXT` (A) into a too small buffer under 65001: buffer filled with no NUL,
     return value larger than the buffer.
   - GDI A functions under a per-process manifest decode by the font's realized charset (DEFAULT_CHARSET
     realizes as 238 here), never as UTF-8.
   - `activeCodePage` values: `UTF-8` → 65001, `ja-JP` → 932 (menu / LoadString A follow it, GDI and
     window text do not), `en-US` → 1252; numeric values ignored.
   - `CharNextA` steps one byte under 65001; `CompareStringA` decodes with the locale code page (1250).
2. **Core inventory** (agent A): main menu path `BuildSalamanderMenus` → `CMenuPopup::LoadFromTemplate2`
   (`LoadStr`) → `menu1.cpp` measure / `menu3.cpp` / `menubar.cpp` draw "UTF-8 first, else A". Cut sites:
   `menu2.cpp` `LoadFromHandle` (callers shellsup.cpp panel menu, drivelst.cpp drive menu, mainwnd3.cpp New
   submenu, finddlg2.cpp Find results, zip.cpp archive menu), `shellsup.cpp` "open"/"explore" copy. A-drawn
   own text: filesbx2.cpp header, gui.cpp CButton / CToolbarHeader, msgbox.cpp, toolbar2/3/4.cpp, dialogs3.cpp,
   dialogs6.cpp, finddlg1/2.cpp, logo.cpp, salamdr4.cpp CTruncatedString, stswnd.cpp, filesbx1.cpp, pack3.cpp,
   editwnd.cpp, common/sheets.cpp (fix: wide drawing). Unterminated A reads into small buffers: pwdmngr.cpp,
   filter.cpp, winlib.cpp, dialogs*.cpp, edtlbwnd.cpp (severity 7, Inbox).
3. **Plug-in inventory** (agent B): FTP drop-down menus via `SetTemplateMenu` → core `LoadFromHandle` (cut:
   "Po&užít existující adr", "&Pokračova"); CodeView / MDView `darkmenu.cpp` (identical) read labels with
   `GetMenuItemInfoA` into `char buf[200]` and draw with `DrawTextA` (21/23 and 20/25 Czech labels cut);
   gitclient's dark menu is wide; "Copyright ©" narrow literals compiled as 0xA9 → U+FFFD under 65001 in About
   boxes and the Plugins Manager (also the core's `VERSINFO_COPYRIGHT_*` in logo.cpp); diskmap / undelete own
   LoadStr copies have the same end-of-buffer check; unterminated A reads in ftp, zip, dbviewer, pictview.

## Decisions

(see spec.md *Clarifications*)

## Implementation

(in progress)

## Findings fixed on the way

## Checks

## Review

## Translations

None expected (no UI string changes).
