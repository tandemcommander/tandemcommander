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
