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

Reference builds for the negative controls (outside the repository): `%TEMP%\tc40_base` (Debug of d1350ae3,
plus `tandemcommander_u8.exe` = the same exe with the `activeCodePage` UTF-8 manifest, `utf8.manifest`) and
`%TEMP%\tc40_base_rel` (the 0.5.0 Release).

1. **Display decoding** (`src/common/salunicode.*`, contract `contracts/display-decoding.md`):
   `SalAcpToWDisplayCp` / `SalAcpToWDisplay` / `SalAcpToWDisplayAlloc` / `SalLegacyAnsiCodePage`; plus
   `SalTextToWDisplayAlloc` and `SalTextToWDisplay` (strict UTF-8 / WTF-8 first, else the display decoding;
   the second counted as `SalU8ToW`). `SalLegacyToU8Alloc` and `SalU8ToWTruncate` decode non-UTF-8 text with
   it (identical to CP_ACP unless the ACP is 65001 - then "(c)" 0xA9 is U+00A9, not U+FFFD).
   `SalSetWindowTextU8`: under ACP 65001 non-UTF-8 text is set wide through the display decoding.
2. **Menu reads** whole and wide: `CMenuPopup::LoadFromHandle` (`menu2.cpp`, `GetMenuItemInfoW`, length query
   for long labels, `SalWToU8Alloc`), the shell background copy of "open"/"explore" (`shellsup.cpp`,
   `GetMenuItemInfoW` + `InsertMenuItemW`, heap buffer), the system menu's Minimize / Maximize labels
   (`mainwnd2.cpp`, `MENUITEMINFOW` + `LoadStrW`), CodeView / MDView `darkmenu.cpp` (identical files,
   `std::wstring`, `GetMenuItemInfoW` length query, W measure / draw, `WM_MENUCHAR` typed character converted
   from the window's encoding - the signature takes the HWND now).
3. **Drawing of code-page text** with wide GDI: new `src/salacpdraw.h` (`SalDrawTextAcp`, `SalTextOutAcp`,
   `SalExtTextOutAcp`, `SalGetTextExtentPoint32Acp`; display decoding + the W function), used in menu1/menu3/
   menubar (menu fallbacks), toolbar2/3/4, pack3, filesbx1:437, filesbx2 (panel header, 8 sites), finddlg2,
   dialogs3 (CWaitWindow), stswnd (size, drag image), fileswn0/9, filesmap, msgbox (check box, hint, alias
   button), gui (progress bar). Windows that draw their own text read it wide (`gui.cpp` CButton,
   CToolbarHeader; `dialogs3.cpp` GrowWidth). Path compaction fallbacks (`editwnd.cpp`, `finddlg1.cpp`) and
   `edtlbwnd.cpp` go through `SalTextToWDisplayAlloc*`; `common/sheets.cpp` caption converted with CP_ACP and
   drawn wide.
4. **Message box** (`msgbox.cpp`): the body is always measured and wrapped on its UTF-16 form (strict UTF-8,
   else the display decoding); the code-page wrap `DuplicateStrAndInsertEOLs` and its A branches are gone;
   the URL is measured UTF-8 first as it is shown.
5. **Splash / About** (`logo.cpp`): `PaintTextW`; status texts through the display decoding; the copyright
   lines as wide literals (`L"" VERSINFO_COPYRIGHT_*`); About's two lines `SetDlgItemTextW`. PictView About the
   same. Default ZIP/TAR plug-in data (`plugins2.cpp`): the copyright as the UTF-8 escape `\xC2\xA9` (the
   stored plug-in data is UTF-8).
6. **One encoding per drawn string**: `PrintDiskSize(..., TRUE)` for the status bar size, the Size column, the
   tile size and the Size column width measure (fileswn2); `LoadStrU8(IDS_INVALID_DATEORTIME)` in the tile date
   line; `LoadStrU8(IDS_AUTOINSTALLPLUGINS)` with the UTF-8 plug-in names (4 sites).
7. **Panel columns** (`fileswn2.cpp` 16 width measures, `fileswn4.cpp` 7 draws, `filesmap.cpp`): convert with
   `SalTextToWDisplay` instead of the strict `SalU8ToW`, so code-page column text (plug-in columns) is drawn
   wide too; the A fallbacks that remain (wide buffer too small) use the wrappers.
8. **Existing A measures of UTF-8 names** (found by the classification): `SplitText` / `TruncateSringToFitWidth`
   (Icons, Thumbnails, Tiles) measure the UTF-16 form; the new header `src/common/salu8extents.h`
   (`SalU8UnitExtentsToBytes`, `SalByteExtentsFit`) gives every byte of a character the extent at its end, so
   the old byte-indexed cut loops stay and always cut at a character boundary. `filesbx1.cpp` label rectangle
   and `fileswn5.cpp` quick-rename width measure wide.
9. **`CTruncatedString`** (`salamdr4.cpp`): a code-page text is converted to UTF-8 in three parts (format head,
   inserted name, tail; offsets recomputed) and cut by the existing wide branch; the byte-based branch is gone.
10. **`LoadStr` reload rule** (`src/common/salloadstr.h` `SalLoadStrMayBeCut`): reload when fewer than 4 bytes
    stay unused (LoadStringA under 65001 stops before a character that does not fit); core `salamdr2.cpp`,
    DiskMap and Undelete copies.

Not changed, recorded (T032 grep of `TextOut|ExtTextOut|DrawText|DrawTextEx|GetTextExtentPoint32|
GetTextExtentExPoint|PathCompactPath` in `src/*.cpp`, `src/common/*.cpp`):
- ASCII only: dialogs5.cpp drive letters, gui.cpp "ABC", msgbox.cpp `FONT_TEST_TEXT`, logo.cpp wordmark
  "Tandem " / "Commander", stswnd.cpp "..."; empty text (`ExtTextOut(..., "", 0)` as a fill): gui, logo,
  finddlg1, svg, themes.
- Dead code: dialogs6.cpp (inside one `/* */` block).
- File content in the viewer's code page: viewer.cpp `MyTextOut`, the fixed-pitch measure.
- `GetTextExtentExPoint` byte-indexed fallbacks of fileswn4.cpp (name and elastic columns) and of
  `GetTextExtentExPointU8`: reached only by text that is not UTF-8 / too long for the wide buffer.
- stswnd.cpp 244 / 345 / 735: reached only when the lenient conversion runs out of memory.
- Plug-ins' own A drawing (dbviewer, filecomp, ...) in the switched state: Inbox (severity 2).

## Findings fixed on the way

- System menu Minimize / Maximize labels (`mainwnd2.cpp`) were read A into a 300-byte buffer and written back:
  cut under 65001 like the shell items (severity 4).
- `LoadStr` (core, DiskMap, Undelete) took a string that LoadStringA stopped before a multi-byte character as
  whole (end-of-buffer check `== size + 1` only) (severity 4).
- Icons / Thumbnails / Tiles measured UTF-8 names as code-page characters (wrong centring and "..." cut points
  for every non-ASCII name; GDI's own code page in the switched state) - `SplitText`,
  `TruncateSringToFitWidth` (severity 3).
- The label rectangle (`filesbx1.cpp`) and the quick-rename editor width (`fileswn5.cpp`) measured UTF-8 names
  as code-page characters: too wide (severity 2).
- Mixed encodings in one string: sizes with the UTF-8 thousands separator and code-page units, the tile date
  line, the plug-in auto-install wait text (severity 3).
- saltests that assumed a code page other than UTF-8 (5 checks failed under a UTF-8-manifest copy also at
  d1350ae3: emoji lossless under 65001, OEM = UTF-8, the legacy case fold of non-UTF-8 bytes) now state both
  cases; the FTP prefix rule under 65001 may only answer "not a prefix" for non-UTF-8 bytes (fails safe).

- Static audit (independent agent, 2026-12-11; no MUST): the measuring fallback for text that is not UTF-8
  (`GetTextExtentExPointU8`) measured with GDI's code page while the text is drawn with the display decoding -
  now measured as drawn, character by character (`SalAcpDisplayCharLen`, new) (S1, severity 3); the registry
  write tolerance `SalRegSetValueExW8` decoded code-page string data with `CP_ACP` while the names of the same
  REGEDIT4 import went through the display decoding - both decode alike now (equal to `CP_ACP` unless the code
  page is UTF-8, then the legacy code page instead of U+FFFD; contract amended) (S2, severity 4);
  `SalTextToWDisplay` with a buffer and size 0 (N2); the copy dialog's subject was copied into `char[MAX_PATH]`
  and could be cut inside a character since it is UTF-8 (`dialogs3.cpp`, heap copy now) (N4, severity 2);
  saltests that assumed a single-byte code page for 0xA9 (N5); the message box's check box and hint were set
  with the code-page function and measured with the display decoding (N6, severity 1).
  Accepted: N1 (a DBCS lead byte in a legacy run pairs with the next byte even when that starts valid UTF-8 -
  mixed legacy DBCS and UTF-8 in one string, display only, severity 1); N3 (a non-ASCII mnemonic typed into the
  CodeView / MDView dark menus under 65001 is not matched - the viewers' windows are code-page windows, the
  ASCII mnemonics and every 1250 / DBCS one work; severity 1); `common/sheets.cpp` keeps `CP_ACP` (it is also
  compiled into tserver without salunicode; its captions are LoadStr text, valid UTF-8 under 65001).
- Menu labels came from `LoadStr` (code page): under ANSI code page 1252 the Czech menus showed `Zmenit`,
  `Prejit` (sandbox state L, 0.5.0 alike). The template loader (`menu2.cpp`) and every `mii.String =
  LoadStr(` of the core take `LoadStrU8` now - the menu keeps and draws UTF-8 (feature 010) (severity 3). The
  other `LoadStr` sinks: Inbox `under-a-code-page-that-cannot-write-the-ui-language-loadstr`.

## Checks

- `python tools/check_encoding.py --strict` → `TOTAL: 0 finding(s)` (after every change below).
- `build.cmd` (Debug x64) → `BUILD SUCCEEDED`; the only warnings are older (salamdr2.cpp C4018, zip.cpp
  C4244). `build.cmd full release` → `BUILD SUCCEEDED` (the Release used in the sandbox).
- saltests (after review 1) → `saltests: 657762 checks, 0 failed`; the copy with the UTF-8 manifest →
  `657736 checks, 0 failed`. Control: the d1350ae3 saltests with the same manifest → 5 failed (the assumptions
  above).
- Host probe `probe464.ps1` (hidden desktop; plain exe and copies with the activeCodePage manifest UTF-8 /
  1250 / 932, Czech, English, Japanese modules; `result_host_fix.txt`, `result_host_base.txt`):
  - d1350ae3 Debug (negative control): 45 pass / 15 fail - About ©, 20 of 21 plug-in Abouts with U+FFFD, the
    context and folder menus 274 px wide (cut labels) instead of 277, the viewers' dark menus.
  - 464 Debug: 60 / 0 (p464_fix4); a later run 55 / 5 with 5 environmental rows: the shell adds the OneDrive /
    Notepad items to the context menu only once its extensions are loaded (504 vs 546 px tall, in every build
    and copy alike) and the viewer title bars active vs inactive. Review 1 confirmed both (SHOULD 1): the probe
    now opens the context menu once unshot and captures the second opening.
  - 464 Debug after review 1 (p464_fix6, `result_host_fix.txt`): 58 / 2 - every context menu now equal; the two
    rows are environmental: `ja-en.eq.main` differs only in the shell icon of `.txt` in one file row (the text
    is identical), `ja-en.eq.dirmenu` only in the submenu arrow of the last item of the plain capture (the old
    paint defect below).
  - SC-004: the plain 464 run against the plain d1350ae3 run differs only in fixture timestamps (menus and
    viewers identical; the context-menu height aside).
- Windows Sandbox (`sbx464.ps1` + `sbx464_in.ps1`, Release, plain-cz, `result_sandbox.txt`; states F fresh
  sandbox switched to 1250 without restart, R 1250 after restart, M1 switched to 65001 while the program runs,
  M2 program restarted, U 65001 after restart, M3 switched back to 1250 without restart, L 1252 after restart):
  63 pass / 11 fail, every fail being an expected difference -
  - 464 is pixel-equal to its own R state in F, M1, M2, U and M3 (tolerance 6 per channel for the accent
    colour after a restart): 55 rows;
  - fix R vs base R differ (11 "FAIL" rows of the equality check, expected): the fresh-sandbox base shows
    `Zmìnit`, `Pøejít` (GDI decodes the code-page labels with the boot charset), the fix the right letters;
  - base M2 and base U differ from fix R (negative controls PASS): cut context labels (`Otevřít v progr`),
    narrower menus, About with U+FFFD and 20 of 21 plug-in Abouts wrong;
  - base F equals fix F (`base.F-negative.differs` FAIL, expected: before the restart both decode alike);
  - L (1252): the fix shows `Vytvořit adresář`, the base `Vytvorit adresár` (main menu) - since the menus take
    UTF-8 labels;
  - About and the 21 plug-in Abouts of the fix pass in F, R, M1, M2, U and L. M3: the fix's own About passes,
    19 of 21 plug-in Abouts wrong (base 20 and its own About wrong). The sandbox diagnostic
    (`sbx_m3diag.ps1`) shows why: after switching back without a restart `GetACP` = 1250 but the GUI font still
    has the boot charset 254 (UTF-8), so GDI A functions of the plug-ins decode 1250 bytes as UTF-8 until
    Windows restarts - Inbox `plug-ins-draw-their-own-code-page-text-with-gdi-a-functions`.
- The paint probe `paint464.ps1` (review 1 MUST, below): 10 starts x 9 popups per run.
- Independent test agent (T036, Windows Sandbox only, Release of 1352d109's sources against the 0.5.0-equivalent
  Release; restarts into 65001, 1250 and 932; Czech UI; light and Dark): no MUST / SHOULD.
  - Shell verbs registered in the sandbox: `日本語 😀 Řídit` whole in the fix (the base cut it after the CJK
    characters under 65001 and showed `“ú–{Œê ?? ?idit` under 932); `&Řezat čtvrtky` whole with the access key
    underlined, and posting `ř` / `Ř` to the popup ran the verb (marker file), light and Dark, under 65001 and
    932 (the base failed under 932); the other shell labels whole (popup 179 px vs the base's 168 px).
  - The 3000-character verb is not reachable: the shell drops a static verb whose label has 100 units or more
    (60 shown; 100 ... 2995 left out of the shell's own verb list). The long-read path is covered by saltests
    (`TestMenuText464`).
  - 1250 and 932: the fix right everywhere (context menu, Dark main menu, Change Drive menu); the base `Pøidat`,
    `Otev?it`, `Zm?nit jednotku`. Under 65001 the Change Drive menu, the user menu, the directory-line menu and
    Edit > Paste (`Vložit (Změnit adresář)`) right; the tab menu not reached; plug-in menus not run.
  - NOTE 1: the partial paint also in a context menu and the Change Drive menu, both builds - added to the Inbox
    item. NOTE 2: Czech UI under 932 keeps `P?ipona` / `?as` in the panel header (the `LoadStr` sinks, Inbox).
    NOTE 3: `SetTemplateMenu` reads labels wide now - a plug-in that put UTF-8 bytes into a Windows menu through
    the A functions would now see them decoded; none in the tree does - stated in the contract.
  - Evidence: `%TEMP%\claude\...\scratchpad\t036\` (not kept in the repository); the 932 and 1250 context-menu
    comparisons are `evidence/after/sbx_t036_*_ctx_fix_vs_base.png`.

## Review

Round 1 (independent agent, refute-first, after b5cc9020):
- Re-measured: host probe 57 / 3 (the 3 environmental, SHOULD 1), negative control 43 / 14, saltests and the
  encoding guard clean; data safety, callers, menu copies and the decisions checked without finding.
- MUST 1: the Czech main-menu popups were sometimes painted incompletely (the last submenu item without its arrow,
  the rows below blank: Files, Options, Left, Edit), seen in 4 of 6 starts of the fix and 0 of 4 of d1350ae3.
  Measured with `paint464.ps1` on the hidden desktop, four interleaved runs of 10 starts x 9 popups: 464
  5, d1350ae3 15, 464 15, d1350ae3 0 damaged popups - in total 464 20 of 180 (12 of 20 starts), d1350ae3 15 of 180
  (10 of 20 starts); an earlier pair 0 of 54 (464) and 4 of 54 (d1350ae3). The damage comes in bursts by time,
  not by build; under cdb no exception tells a damaged start from a clean one. The defect is older than the feature and not more frequent with it; the paint code
  (`PaintAllItems`, `DrawItem`) is unchanged by 464 - Inbox
  `a-main-menu-popup-opened-with-the-keyboard-is-sometimes` (severity 3, cause not found) and a release-checklist
  line asking whether a person sees it.
- SHOULD 1 (context-menu height not deterministic): the probe warms the context menu up (above).
- SHOULD 2 (no saltests check of the wide menu read): the read moved into `src/common/salmenutext.h`
  (`SalMenuItemTextU8Alloc`, used by `CMenuPopup::LoadFromHandle`); saltests insert Czech, 300-unit, empty and
  © labels and read them through buffers of 600, 19, 8 and 64 units.
- SHOULD 3 (labels still code page): Edit → Paste (`mainwnd3.cpp`, heap-sized buffer now), the tab-key labels
  (`SetTabKeyLabel`, the tab menu in `tabwnd.cpp`) and the panel-background Paste / Paste Shortcuts / New items
  (`shellsup.cpp`, which passed code-page text to `SalInsertMenuItemU8`) take `LoadStrU8`.
- NOTE: the contract named a wrapper that does not exist and an assert that is not there - corrected; the plug-in
  subject line (`plugins3.cpp`) copied UTF-8 into `char[1000]` with `lstrcpyn` - a heap copy now; tasks T033-T039
  and this section - done.

Round 2 (independent agent, refute-first, after 1352d109): no MUST.
- Re-measured: saltests 657736 / 0 failed in the reviewer's run (the UTF-8-manifest count; the plain saltests
  gives 657762 / 0 failed - both rechecked after the fixes below); a negative control of the wide menu read
  (second read switched off) returns the cut text, so `TestMenuText464` catches it; data safety, callers
  (`SetTemplateMenu` users, `drivelst.cpp`'s label compare against `LoadStrU8`) and the decisions checked.
- Round-1 MUST 1 confirmed independently: 22 alternating single starts, 464 15 of 99 damaged popups (10 of 11
  starts), d1350ae3 13 of 99 (8 of 11) - the same old defect, always "New" / "Exit" in Files and "Customize" and
  below in Options (detail added to the Inbox item).
- SHOULD 1: the reporter's own case - the empty panel area's menu - had no probe. The reviewer drove it
  (`probe/bkgnd464.ps1`, right click below the items; `probe/result_bkgnd_review2.txt`): d1350ae3 with the UTF-8
  manifest shows `Otev`, `Otevřít v Termin`, `Ctrl+`, `Udělit přístup`, `Nov`
  (`evidence/before/host_u8-cz_background_menu.png`), 464 every label whole and pixel-equal to the plain exe
  under 1250 (`evidence/after/host_u8-cz_background_menu.png`).
- NOTE 2: the Paste labels were built with `_snprintf_s(_TRUNCATE)`, which could cut inside a UTF-8 character
  (only above 500 bytes): the suffix is now left out instead; the archive panel's Paste label (`shellsup.cpp`)
  was still code-page text into `char[220]` - `LoadStrU8` and the same rule now. Build, saltests 657762 / 0,
  encoding guard 0, host probe plain-cz / u8-cz 16 / 0 after the change.
- NOTE 3: the `SetTemplateMenu` note is in the contract (814483b1).

## Translations

None expected (no UI string changes).
