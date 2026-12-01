# Research - 444-plugin-fkey-hotkeys

## R1 What the case table did to key codes

- Decision: drop the case mapping; the lookup uses the key-down's virtual-key code unchanged.
- Rationale: `UpperCase[i] = CharUpperA(i)` in the ANSI code page. Virtual keys of letters are
  'A'..'Z' (0x41..0x5A) whatever Caps Lock says, so the table never changed a letter. It changed
  0x61..0x6F (VK_NUMPAD1..VK_DIVIDE -> 'A'..'O'), 0x70..0x7A (VK_F1..VK_F11 -> 'P'..'Z') and,
  by code page, codes above 0x80 (cp1250: 0xBA -> 0xAA, 0xBE -> 0xBC, 0xBF -> 0xAF, 0xE2 -> 0xC2;
  cp1252: 0xE0..0xFE -> 0xC0..0xDE). Stored bindings come from the hot-key control
  (`HKM_GETHOTKEY`, `CPluginKeys::GetHotKey`, `src/dialogs5.cpp`) or a plug-in's `SALHOTKEY` -
  both real virtual-key codes. The "caps lock" comment of the old line has no case to cover.
- Alternatives: upper-case only 'a'..'z' as the item's wording says - that range *is* the keypad
  and F-key codes, so it would keep the defect; rejected (spec *Clarifications*).

## R2 Where the rule lives

- Decision: `src/common/salpluginhotkey.h`, header-only, `SalPluginHotKeyFromKeyDown(vk, ctrl,
  shift, alt, extended)` -> `WORD` (0 = never matches). `QueryHotKey` keeps reading the modifier
  state (`GetKeyState`) and the extended bit of `lParam`.
- Rationale: CLAUDE.md *Working method* (pure decisions in `src/common/` with `saltests`); the item's
  *Expected*.
- Alternatives: inline fix in `QueryHotKey` only - not testable without the GUI.

## R3 Callers and consequences

- `CPlugins::HandleKeyDown` <- `CFilesWindow::OnSysKeyDown` (`src/fileswn0.cpp`, after the panel's
  keys, before 346's Shift+F6) and the command line (`src/editwnd.cpp`). No other caller of
  `QueryHotKey`. `FindHotKey` (also used by Plugins Manager and the load-time integrity check)
  is unchanged.
- A Shift+F6 binding kept at load (`IsSalHotKeyKeptAtLoad`, 346) now runs from the panel instead of
  Rename in Place - intended by the item; the changelog names it.
- Code above 0xFF: the old code truncated `(BYTE)wParam`; key-down codes are at most 0xFE, so the
  new rule returns 0 (no match) instead of a truncated code - conservative.
