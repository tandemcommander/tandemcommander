# Fix log - 444-plugin-fkey-hotkeys

Backlog item `plug-in-hot-keys-on-f-keys-never-run-f-keys-run-commands` - Plug-in hot keys on
F-keys never run; F-keys run commands bound to letters. No maintainer decisions in the item.

## Measurement before (main 268bad36)

- Site unchanged: `src/plugins2.cpp`, `CPlugins::QueryHotKey`:
  `BYTE vk = UpperCase[(BYTE)wParam];` - `UpperCase[]` (`src/common/str.cpp`) is `CharUpperA` of
  each byte in the ANSI code page.
- Callers (Grep `HandleKeyDown|QueryHotKey`): `CFilesWindow::OnSysKeyDown` (`src/fileswn0.cpp`,
  after the panel's own keys, before 346's Shift+F6) and `CEditWindow` (`src/editwnd.cpp`, the
  command line). `QueryHotKey` has no other caller.
- What the table changes: virtual keys of letters are 'A'..'Z' (0x41..0x5A) and never change; it
  changes 0x61..0x6F (VK_NUMPAD1..VK_DIVIDE -> 'A'..'O'), 0x70..0x7A (VK_F1..VK_F11 -> 'P'..'Z';
  VK_F12 0x7B '{' stays) and, by code page, codes above 0x80 (cp1250: VK_OEM_PERIOD 0xBE ->
  0xBC VK_OEM_COMMA, VK_OEM_1 0xBA -> 0xAA, VK_OEM_2 0xBF -> 0xAF, VK_OEM_102 0xE2 -> 0xC2).
- Default plug-in hot keys on such keys: `grep -rn "SALHOTKEY(VK_\|SALHOTKEY(0x" src/plugins` -> none.
- Probe `probe/hk444_probe.ps1` (new; keys SENT to the panel list with the modifier state set, the
  technique of 346's probe; Undelete's menu item ID 1 rebound in the registry between three starts):

  ```text
  powershell -File tools\run_on_hidden_desktop.ps1 -Log <scratch>\result_before.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File <scratch>\hk444_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label before -Lib specs\098-long-path-overruns\probe\fix_probe_lib.ps1 -OutFile <scratch>\rows_before.txt"
  ```

  Result `probe/result_before.txt`: **PASS 6, FAIL 3**, registry restored identical:
  - S1 F6-NOT-U FAIL - Ctrl+Shift+F6 opened Undelete (bound to Ctrl+Shift+U)
  - S2 F6-RUNS FAIL - Undelete bound to Ctrl+Alt+F6: the key opened nothing
  - S3 NUM1-NOT-A FAIL - Ctrl+Alt+Numpad1 opened Undelete (bound to Ctrl+Alt+A)
  - controls U-RUNS, U-NOT-F6, A-RUNS PASS.
  (The before run printed "key-down not answered within the timeout" behind the rows where a
  dialog opened: the modal dialog holds the sent key-down. The probe now prints that note only when
  nothing opened - a cosmetic change made after the before run.)

## Decisions

- *Expected* "only letters are upper-cased": letter key codes are already upper case, so the
  lookup uses the key code unchanged (spec *Clarifications*).
- The keypad and OEM key mappings are the same defect at the same site (severity 4): fixed here.

## Analyze

One run: CRITICAL 0, HIGH 0. MEDIUM C1 (no changelog task) -> T011 added; MEDIUM C2 (the probe drives
the panel, not the command line) accepted - the command line calls the same `HandleKeyDown` /
`QueryHotKey`, and the person check covers it; LOW U1 -> F24 added to the checks of T003; LOW U2
(Caps Lock not modelled) accepted - letter codes do not depend on Caps Lock (research R1).

## Implementation

- `src/common/salpluginhotkey.h` (new): `SalPluginHotKeyFromKeyDown(vk, ctrl, shift, alt, extended)`
  - the key code as it is, `HOTKEYF_*` modifiers, `HOTKEYF_EXT`; 0 for code 0 or above 0xFF.
- `src/plugins2.cpp` `CPlugins::QueryHotKey`: uses it instead of `UpperCase[(BYTE)wParam]`; a 0
  result returns FALSE (as `vk == 0` did). Callers unchanged: `CPlugins::HandleKeyDown` <-
  `CFilesWindow::OnSysKeyDown` (`src/fileswn0.cpp`) and the command line (`src/editwnd.cpp`).
- Comments that described the old lookup ("QueryHotKey looks F6 up as U"): `src/common/salrenamekey.h`,
  `src/keyboard.cpp` (`IsSalHotKeyKeptAtLoad`), `src/fileswn0.cpp` (before the Shift+F6 check).
- `src/saltests/saltests.cpp`: `TestPluginHotKey444` (F1..F12, F24, letters, digits, keypad 0x60..0x6F,
  12 OEM keys, modifiers, extended flag, 0 / 0x100 / 0x175). Formatted with clang-format on the new
  lines only (the file as a whole is not clang-format clean - pre-existing).

## Checks

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- `.\build.cmd` -> `BUILD SUCCEEDED`, exit 0.
- `saltests.exe` -> `saltests: 287922 checks, 0 failed`.
- Negative control: the header's return temporarily replaced by the old rule
  (`CharUpperA` of the byte, as `UpperCase[]` is built), built, saltests -> **59 failed** (the F-key,
  keypad and code-page OEM rows); the real header restored, rebuilt -> 0 failed.
- Probe after: `powershell -File tools\run_on_hidden_desktop.ps1 -Log ... -CommandLine "powershell
  -NoProfile -ExecutionPolicy Bypass -File specs\444-plugin-fkey-hotkeys\probe\hk444_probe.ps1 -Exe
  build\tandemcommander\Debug_x64\tandemcommander.exe -Label after -OutFile
  specs\444-plugin-fkey-hotkeys\probe\result_after.txt"` -> **PASS 9, FAIL 0** (before 6 / 3);
  registry restored identical (SHA-256 33887CDB... before and after).
- The item's measurement repeated: Ctrl+Shift+F6 no longer opens Undelete (S1 F6-NOT-U), a
  Ctrl+Alt+F6 binding runs (S2 F6-RUNS).

## Translations

None: no UI string, menu or dialog changed.

## Owed to a person (release checklist)

- With a real keyboard: bind an Undelete command to Ctrl+Alt+F6 in Plugins Manager; the key in a
  panel and in the command line opens Undelete; with a Ctrl+Alt+A binding, Ctrl+Alt+Numpad1 runs
  nothing (feature 444). NOT DRIVEN on the hidden desktop (no real keyboard; the probe sends the
  messages to the panel list).

## Changelog

`CHANGELOG.md` has no `## [Unreleased]` section (the tree's top section is the released 0.4.0); the
entry text is in `closing-report.md` and goes to the maintainer (SKILL step 8.5).

## Review

### Review 1 (refute-first, general-purpose agent)

MUST 0. Re-ran saltests (287922 / 0) and a copy of the probe with three extra rows on the hidden
desktop: 17 PASS / 0 FAIL, registry identical - S4 a kept Shift+F6 binding now opens Undelete
instead of Rename in Place (intended, item *Notes*), S5 a Ctrl+Alt+Numpad1 binding runs and Ctrl+Alt+A
does not, S6 a Ctrl+Alt+F12 binding runs. Negative control recomputed under cp1250: exactly the 59
failures recorded. The hot-key control (HKM_GETHOTKEY, hidden window) stores Ctrl+Alt+F6 as 0x0675
and Ctrl+Alt+Numpad1 as 0x0661 - what the new lookup builds. Callers enumerated: only
`HandleKeyDown` from the panel and the command line.

- SHOULD 1 - `src/plugins/shared/spl_base.h` (SALHOTKEY comment): the example
  `SALHOTKEY(VK_F1, HOTKEYF_CONTROL | HOTKEYF_ALT | HOTKEYF_EXT)` can never match (an F-key is not
  extended). **Fixed** (severity 3, comment only): the example drops `HOTKEYF_EXT` and says the flag
  belongs to extended keys. Not a plug-in interface change: the comment's own contract line already
  lists only CONTROL / SHIFT / ALT; no type, value or ABI changes. Full Debug build `BUILD SUCCEEDED`.
- NOTE 1 - an Alt+NumpadN binding (never reserved by `IsSalHotKey`) used to be dead and now runs,
  taking that key from typing Alt-codes in the command line / quick search. Accepted, recorded: only
  a binding the user makes themselves; reserving keypad keys would change what Plugins Manager
  accepts - beyond the item.
- NOTE 2 - Ctrl+Shift+F6 is an accelerator in real use (Restore Selection), so row F6-NOT-U proves the
  lookup only; Ctrl+Alt+F6 has no accelerator row. Real keyboard and the command line: owed to a
  person (release checklist line).
- NOTE 3 - the changelog text must name the kept Shift+F6 binding: done in `closing-report.md`.
- NOTE 4 - `src/keyboard.cpp` `case VK_F11: // 0x80`, `case VK_F12: // 0x81` (wrong codes, pre-existing):
  **fixed** to 0x7A / 0x7B.

## Findings fixed on the way (severity 5 or less)

- The numeric keypad (0x61..0x6F -> A..O) and code-page OEM keys (cp1250 '.' -> ',') were mapped
  by the same table: fixed with the F-keys; saltests rows (keypad, 12 OEM keys), probe row
  NUM1-NOT-A FAIL -> PASS.
- `spl_base.h` SALHOTKEY example with `HOTKEYF_EXT` on an F-key (review SHOULD 1): comment fixed.
- `keyboard.cpp` wrong hex comments of VK_F11 / VK_F12 (review NOTE 4): fixed.
