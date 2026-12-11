---
title: Context menus cut shell item labels under the UTF-8 code page (65001)
type: bug
status: in-progress
severity: 5
area: encoding
source: github#40
who: agent
created: 2026-12-10
updated: 2026-12-11
verified: 2026-12-11 d1350ae3
effort: M
feature: 464
related: [registry-editor-view-confirm-f3-shows-a-whole-non-ascii-text]
depends-on: []
reason: -
---

# Context menus cut shell item labels under the UTF-8 code page (65001)

## Problem

The panel's context menu (right click on a file, folder or the empty panel area) shows the
Windows shell's items with their labels cut off at the end, seemingly at random: "Otevřít"
reads "Otev", "Otevřít v Terminálu" reads "Otevřít v Termin", and a shortcut column
"Ctrl+..." reads "Ctrl" or only "Ct". The program's own items are whole.

Cause (measured, see *Evidence*): the core copies a shell menu into its own owner-drawn
popup (`CMenuPopup`) through the **code-page** API `GetMenuItemInfoA`. With the Windows
option "Beta: Use Unicode UTF-8 for worldwide language support" (ANSI code page 65001),
`GetMenuItemInfoA` itself returns the text cut to **as many bytes as the text has
characters** - each accented letter takes two UTF-8 bytes, so one character per accented
letter is lost from the end, the cut keeping whole characters. The more diacritics a label
has, the more of its end (the shortcut column first) disappears - hence "at random". With
code page 1250 (and any single-byte code page) the text comes back whole, which is why it was
not seen on the measuring machine.

## Evidence

- GitHub issue #40: https://github.com/tandemcommander/tandemcommander/issues/40 - original
  text in `issue.md`; the reporter's version is not stated (current release 0.4.0). The
  maintainer's comment of 2026-12-10 asked the reporter to confirm ACP 65001 - no answer yet.
- Code at `8598276b`:
  - `src/menu2.cpp:1044` `CMenuPopup::LoadFromHandle` - `char buff[2048]`,
    `MENUITEMINFOA_NEW`, `GetMenuItemInfo(HWindowsMenu, i, TRUE, ...)` (the A form) with
    `MIIM_STRING`; the text goes to `CMenuItem::SetText(p, mii.cch)`. The submenus are loaded
    the same way (`SetTemplateMenu(mii.hSubMenu)`).
  - `src/menu1.cpp:270` `CMenuItem::DecodeSubTextLenghtsAndWidths` and `src/menu3.cpp:918`
    (`CMenuPopup` item drawing) treat the column text as UTF-8 (`SalU8ToWAlloc`) with an ANSI
    fallback for invalid UTF-8. Under code page 1250 the shell text is invalid UTF-8, so the
    fallback measures and draws it consistently; under 65001 the already cut text is valid
    UTF-8 and is drawn as cut.
  - `src/shellsup.cpp:2377` (`ShellAction`, panel background menu): copies the shell's
    "open" / "explore" items into `ContextSubmenuNew`'s menu with `GetMenuItemInfo` (A,
    `MIIM_TYPE`, `char itemName[500]`) and `InsertMenuItem` (A). Under 65001 that text is cut
    **twice** (here, and again in `LoadFromHandle`) - "Otevřít" → "Otevř" → "Otev", exactly the
    reporter's "Otev" (inferred from the measured rule, not driven end to end).
  - Callers of `SetTemplateMenu` that load a Windows menu through `LoadFromHandle`:
    `src/shellsup.cpp:2497` (panel context menu), `src/drivelst.cpp:4163` (drive context
    menu), `src/mainwnd3.cpp:5890` (the *New* submenu), `src/finddlg2.cpp:1518` (Find
    results), `src/zip.cpp:5148`, and the FTP plug-in's `salMenu->SetTemplateMenu(subMenu)`
    (`src/plugins/ftp/dialogs1.cpp`, `dialogs7.cpp`, `dialogs8.cpp`) through the plug-in
    interface.
  - `src/menu2.cpp:1006` `CMenuPopup::GetStatesFromHWindowsMenu` reads `MIIM_STATE` only -
    not affected. `src/shellsup.cpp:1317`, `:2454` and `src/shellib.cpp:2647` read no text.
- Measured 2026-12-10 with a scratch program (not in the tree) that creates a popup with wide
  texts and reads them with `GetMenuItemInfoA`, built twice - without a manifest (ACP 1250)
  and with an `activeCodePage = UTF-8` manifest (ACP 65001):

  | Item text | ACP 1250: `cch`, text | ACP 65001: `cch`, text |
  |---|---|---|
  | Otevřít | 7, whole | 6, `Otevř` |
  | Otevřít v Terminálu | 19, whole | 18, `Otevřít v Termin` |
  | Kopírovat jako cestu (tab) Ctrl+Shift+C | 33, whole | 33, `...(tab)Ctrl+Shift+` |
  | Přidat do oblíbených (tab) Ctrl+D | 27, whole | 27, `...(tab)Ct` |

  With a 2048-byte buffer offered, Windows itself cut the returned string (and `cch`) - the
  fault is in the A conversion, not in the program's buffer size.

## Expected

The context menus show every shell item's label and shortcut whole, under any ANSI code page
(1250, 65001, 932, ...), and characters outside the code page are not turned into "?".

## Approach

- `CMenuPopup::LoadFromHandle`: read each item with `GetMenuItemInfoW` (wide buffer; ask the
  length first with `dwTypeData = NULL`, or grow the buffer, so a long label is never cut) and
  store it with `SalWToU8` - the columns are UTF-8 already.
- `ShellAction` background menu (`src/shellsup.cpp:2377`): copy the items with
  `GetMenuItemInfoW` / `InsertMenuItemW`.
- Look for other code-page reads of a menu's text on the way (`GetMenuString`, A forms of
  `MENUITEMINFO` with `MIIM_STRING` / `MIIM_TYPE`), core and plug-ins.
- Probe: the measuring machine has ACP 1250; a probe copy of `tandemcommander.exe` with an
  `activeCodePage = UTF-8` manifest (`mt.exe -updateresource`, the method of the item
  `registry-editor-view-confirm-f3-shows-a-whole-non-ascii-text`) runs with ACP 65001 for
  itself, so the hidden-desktop probe can open the panel's context menu and read the
  `CMenuPopup` item texts (and painted width) on a file and on the empty panel area; negative
  control: the same probe on the unfixed build shows the cut texts. A `saltests` check needs no
  window: a wide menu read through the new path returns the whole text.
- Person step: one check on a machine with the system-wide UTF-8 option on (line of
  *Manual checks owed before the next release*).

## Notes

Severity 5: does a function not work (unusable text) but a workaround exists? yes - every shell
item of the context menus is mislabelled on systems with the UTF-8 option (the workaround is to
turn it off) - one reporter, an opt-in Windows setting; GitHub labels: bug, ai backlog.
The reporter's ACP 65001 is not confirmed yet; the measured rule reproduces both quoted labels
exactly. No earlier feature handled `LoadFromHandle`'s text (feature history searched for
`#40`, `LoadFromHandle`, `GetMenuItemInfoA`). Related known cases of ACP 65001: features 237 /
256 (popup mnemonics), 257 and the registry editor items.

## Log

- 2026-12-10 — created (source github#40)
- 2026-12-10 — fields set from the issue text and labels; cause measured (GetMenuItemInfoA under ACP 65001)
- 2026-12-10 — moved to Next position 1
- 2026-12-11 — verified at d1350ae3: still present at d1350ae3: shell menu labels cut under ACP 65001 - hidden desktop with a UTF-8 manifest copy and Windows Sandbox with system-wide ACP 65001 (Otevr, Otevrit v Termin, Kopirova)
- 2026-12-11 — run started, feature 464
