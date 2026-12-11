# Research - 464-shell-menu-utf8-labels

All facts below were measured or read at `d1350ae3` (fix-log *Measurements before*, `evidence/`).

## R1 - Why the shell labels are cut

- **Decision**: read every Windows menu item's text with `GetMenuItemInfoW` (length query with
  `dwTypeData = NULL` first, then a heap buffer of `cch + 1` units) and store it as UTF-8 (`SalWToU8Alloc`).
- **Rationale**: `GetMenuItemInfoA` / `GetMenuStringA` under ACP 65001 (and 932) return at most as many bytes as
  the text has UTF-16 units, whatever buffer is offered (`evidence/api-truth-table.md`); no A-side buffer size
  fixes it. `CMenuItem` columns are already drawn "UTF-8 first" (feature 010), so UTF-8 is the native form; the
  readers of `CMenuItem::String` handle UTF-8: hot-key assignment takes an ASCII letter only
  (`SalMenuHotKeyPos`, 236), the popup's key match is wide (`SalMenuKeyMatch`, 237 / 256), the bar's
  `SalMnemonicMatchW`. `FillMenuHandle` (A insert of `String`) and `GetItemInfo(MENU_MASK_STRING)` have no
  caller for menus loaded from a handle (the drive menu reads back its own items; the plug-ins read their own).
- **Alternatives**: bigger A buffer (refuted by measurement); the ACP form stored (keeps characters outside the
  code page as "?", FR-003).
- The 2048-byte cap goes: a label is as long as Windows gives it (stand rule "never cut").

## R2 - The empty panel area's menu (ShellAction)

- **Decision**: copy the shell's "open" / "explore" items with `GetMenuItemInfoW` (heap buffer, length asked
  first) and `InsertMenuItemW`.
- **Rationale**: the A copy cut the label once (`char itemName[500]`, A read) before `LoadFromHandle` cut it
  again - the reporter's "Otev".

## R3 - Other A reads of menu text (inventory)

- Core: `src/mainwnd2.cpp` (system menu "Minimize" / "Maximize" read with `GetMenuItemInfo` A into `buff[200]`,
  a key appended, written back) - under 65001 a label with accents is cut ("Réduire" → "Rédui" + key) →
  **fixed here** with the W pair (finding on the way, severity 2). `shellsup.cpp:1317`, `:2454`,
  `shellib.cpp:2647`, `menu2.cpp:1006` read no text.
- Plug-ins (shipped): `codeview` / `mdview` `darkmenu.cpp` (Dark theme, own labels; `char buf[200]`, A read,
  `DrawTextA`) → ported to wide (R6). `folders/fs2.cpp`, `zip/dialogs2.cpp`, `gitclient/gcchrome.cpp` read no
  text or are wide. FTP: `salMenu->SetTemplateMenu` → core `LoadFromHandle` (R1 covers it).

## R4 - The program's own text drawn with A GDI functions

- **Measured**: GDI's A functions decode with a code page of their own - the font's charset code page under a
  per-process manifest (238 → 1250 here, so UTF-8 bytes become "NĂˇzev"), 65001 under the system-wide setting,
  1252 in the running process after the setting was switched (cp1250 bytes become "Poíkazy"). `LoadStringA`,
  the A menu functions and `SetWindowTextA` use the process ANSI code page (CP_ACP), which is right in every
  state.
- **Decision**: code-page text that is drawn or measured is converted to UTF-16 by the program (R5 rule) and
  drawn / measured with the W function; UTF-8 text keeps its existing UTF-8-first rule and its fallback branch
  uses the R5 rule instead of the A function. Measure and draw of one text use the same conversion. Sites and
  their classes: `gdi-sites.md` (agent classification, copied into `evidence/`), summary in plan.md.
- **Alternatives**: fonts created with a charset matching the ACP (does not cover the system-wide 65001 or the
  switched state; GDI has no UTF-8 charset); `LoadStrU8` everywhere (would change hundreds of call sites and
  their buffers; the drawing sites are fewer).

## R5 - The display decoding rule (`SalAcpToWDisplay`)

- **Decision**: a new helper pair in `src/common/salunicode.{h,cpp}`:
  - ACP is not 65001 → exactly `MultiByteToWideChar(CP_ACP, 0, ...)` (what `DrawTextA` did whenever the font's
    charset matched the ACP - pixel-identical under 1250 / 1252 / 932);
  - ACP is 65001 → valid UTF-8 sequences decode as UTF-8; every run of bytes that is not valid UTF-8 decodes
    with the system locale's legacy ANSI code page (`LOCALE_IDEFAULTANSICODEPAGE` of `LOCALE_SYSTEM_DEFAULT`;
    1252 when that is 65001, 0 or not installed).
  - A pure core takes `acp` and `legacyCp` as parameters (`SalAcpToWDisplayCp`), so `saltests` checks the 65001
    branch on a 1250 machine.
- **Rationale**: under 65001 a byte string that is not valid UTF-8 cannot have come from the ANSI code page; it
  is legacy text - the "©" (0xA9) compiled into the program and the plug-ins on the build machine (cp1250),
  configuration text written before the user switched, ... Decoding it with the legacy code page shows "©" and
  Czech letters instead of U+FFFD. Measured: under the system-wide setting the system locale's
  `LOCALE_IDEFAULTANSICODEPAGE` is still 1250 (`probe/explore/nlsinfo.ps1`).
- **Alternatives**: U+FFFD (today's result, the symptom); Latin-1 (right only for "©"); a per-site fix of 40
  plug-in About boxes (many changes, the same result).

## R6 - CodeView / MDView Dark menus

- **Decision**: port `darkmenu.cpp` (identical in both plug-ins) to wide: `std::wstring` label, read with
  `GetMenuItemInfoW` (length query), measure `GetTextExtentPoint32W`, draw `DrawTextW`, `WM_MENUCHAR` matched
  wide (`CharUpperW` of the letter after '&'; the character from an A window converted with CP_ACP) - the model
  is gitclient's `gcdarkmenu.cpp` (wide, fine under 65001).

## R7 - The copyright sign

- The narrow literal "©" in `VERSINFO_COPYRIGHT*` is byte 0xA9 (the build machine's cp1250). Under 65001 it was
  U+FFFD in: the plug-ins' About boxes (`SalMessageBox` → `CMessageBox`: body not valid UTF-8 → A measuring and
  `SalSetDlgItemTextU8`'s A fallback), the Plugins Manager (`SetBasicPluginData` → `SalLegacyToU8Alloc`: CP_ACP
  decode), the splash / About of the core (`logo.cpp` `PaintText` and `SetDlgItemText` A), PictView's About
  (`SetDlgItemText` A).
- **Decision**: R5 everywhere these paths decode code-page text: `SalSetWindowTextU8`'s fallback under ACP 65001
  (W with R5; unchanged A call otherwise), `SalLegacyToU8Alloc`'s fallback (R5 instead of a bare CP_ACP
  decode - identical except under 65001), the message box's A measuring (R4), `logo.cpp` (R4 for `PaintText`,
  wide literals for the two `SetDlgItemText`), PictView's About (wide literal as gitclient's About,
  `L"" VERSINFO_COPYRIGHT`).
- 932 and other code pages without "©" at 0xA9: unchanged (spec clarification).

## R8 - LoadStr's end-of-buffer check

- `LoadStr` reloads a string at the buffer's start only when it filled the rest of its ring buffer exactly
  (`remaining == size + 1`). Under 65001 / DBCS `LoadStringA` stops before a multi-byte character that does not
  fit, so the buffer is not filled to the end and the cut string is returned.
- **Decision**: reload when fewer than 4 bytes (the longest UTF-8 sequence) stay unused - pure rule
  `SalLoadStrMayBeCut(remaining, size)` in a header with `saltests` checks; the same in the shipped plug-ins'
  own copies (diskmap, undelete) if their copies have the same test.

## R9 - Test environments

- Host hidden desktop: the program as built (ACP 1250) and a copy with an `activeCodePage` manifest (`UTF-8` →
  65001, `ja-JP` → 932 for the A menu / string functions, `en-US` → 1252), made with `mt.exe -updateresource`.
  The per-process copy does NOT reproduce the system-wide GDI behaviour (R4): it is a check of the menu text
  reads and of the conversions, not of what a user sees.
- Windows Sandbox (`wsb` CLI; the sandbox window on the hidden desktop through `run_on_hidden_desktop.ps1`;
  Release builds, the Sandbox has no debug CRT): states "1250", "65001 system-wide" (registry
  `HKLM\SYSTEM\CurrentControlSet\Control\Nls\CodePage` ACP / OEMCP / MACCP = 65001 + in-sandbox restart,
  measured to survive), "switched on, not restarted", "switched back off, not restarted". The oracle is the
  comparison of PrintWindow captures of the same surfaces with the 1250 reference.
