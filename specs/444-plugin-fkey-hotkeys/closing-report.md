# Closing report - 444-plugin-fkey-hotkeys
Backlog item: plug-in-hot-keys-on-f-keys-never-run-f-keys-run-commands - Plug-in hot keys on F-keys never run; F-keys run commands bound to letters
Outcome: closed

## What changed

- `src/common/salpluginhotkey.h` (new, header-only): `SalPluginHotKeyFromKeyDown(vk, ctrl, shift, alt,
  extended)` - the hot key a key-down looks up among the plug-in commands: the virtual-key code as it
  is, the `HOTKEYF_*` modifiers, `HOTKEYF_EXT`; 0 for code 0 or above 0xFF.
- `src/plugins2.cpp` `CPlugins::QueryHotKey`: uses it instead of `UpperCase[(BYTE)wParam]` (the
  character case table that turned F1..F11 into P..Z, the keypad into A..O and, by code page, OEM keys
  into others). Callers unchanged: the panel (`CFilesWindow::OnSysKeyDown`) and the command line.
- `src/saltests/saltests.cpp`: `TestPluginHotKey444` (118 checks).
- Comments: `src/common/salrenamekey.h`, `src/keyboard.cpp` (`IsSalHotKeyKeptAtLoad`; VK_F11 / VK_F12 hex
  codes), `src/fileswn0.cpp` (a kept Shift+F6 binding now runs before the rename);
  `src/plugins/shared/spl_base.h` - the `SALHOTKEY` example no longer puts `HOTKEYF_EXT` on an F-key
  (comment only, no ABI change).
- No UI text, no translations, no stored data, no plug-in interface change.

## Measurements (before / after, commands)

Probe `specs/444-plugin-fkey-hotkeys/probe/hk444_probe.ps1` through `tools\run_on_hidden_desktop.ps1`
(keys sent to the panel list with the modifier state set; Undelete's menu item ID 1 rebound in the
registry between three starts; registry backed up, restored and verified):

| Row | main 268bad36 | 444 |
|---|---|---|
| S1 U-RUNS (Ctrl+Shift+U bound) | PASS | PASS |
| S1 F6-NOT-U (Ctrl+Shift+F6 unbound) | FAIL - opened Undelete | PASS |
| S2 F6-RUNS (Ctrl+Alt+F6 bound) | FAIL - nothing | PASS |
| S2 U-NOT-F6 | PASS | PASS |
| S3 A-RUNS (Ctrl+Alt+A bound) | PASS | PASS |
| S3 NUM1-NOT-A (Ctrl+Alt+Numpad1 unbound) | FAIL - opened Undelete | PASS |
| totals (with 3 START rows) | 6 PASS / 3 FAIL | 9 PASS / 0 FAIL |

Results: `probe/result_before.txt`, `probe/result_after.txt`; registry identical after both runs.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- `.\build.cmd` -> `BUILD SUCCEEDED` (Debug x64, also after the review fixes).
- `saltests.exe` -> `saltests: 287922 checks, 0 failed`; negative control (the old `CharUpperA` rule
  in the header) -> 59 failed.
- Probe 9 / 0 (above).

## Reviews (findings and what was done)

One refute-first review: MUST 0. Its own probe copy with three more rows (a kept Shift+F6 binding
runs, a Ctrl+Alt+Numpad1 binding runs, a Ctrl+Alt+F12 binding runs): 17 / 0. It checked that the
Plugins Manager hot-key control stores Ctrl+Alt+F6 as 0x0675 and Ctrl+Alt+Numpad1 as 0x0661 - what the
new lookup builds.
- SHOULD 1 `spl_base.h` SALHOTKEY example with `HOTKEYF_EXT` on VK_F1 - fixed (comment).
- NOTE 4 wrong hex comments of VK_F11 / VK_F12 in `keyboard.cpp` - fixed.
- NOTE 1 an Alt+NumpadN binding now runs and takes the key from typing Alt-codes - recorded (only a
  binding the user makes; reserving keypad keys would change what Plugins Manager accepts).
- NOTE 2 Ctrl+Shift+F6 is an accelerator in real use; the real keyboard and the command line are owed
  to a person - release-checklist line.
- NOTE 3 the changelog must name the kept Shift+F6 binding - in the entry below.

## Owed to a person (the lines added to the release checklist)

`manual-checks-owed-before-the-next-release`, one line (feature 444): with a real keyboard, an Undelete
binding on Ctrl+Alt+F6 runs from a panel and from the command line; with a Ctrl+Alt+A binding,
Ctrl+Alt+Numpad1 runs nothing.

Changelog: `CHANGELOG.md` has no `## [Unreleased]` section, so the entry is here for the maintainer
(SKILL step 8.5):

```text
- **A plug-in command bound to an F-key never ran, and an F-key or numeric-keypad key could run the
  command bound to a letter** (feature 444). A hot key such as Ctrl+Alt+F6 assigned in Plugins Manager
  was looked up as Ctrl+Alt+U, Numpad 1 as A, and on some code pages '.' as ','. The key is now looked
  up as itself: F-key and keypad bindings run, and no key runs another key's command. A Shift+F6
  plug-in binding kept from before 0.3.0 now runs instead of Rename in Place (your own binding wins);
  remove it in Plugins Manager to get Rename in Place back.
```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- The numeric keypad (0x61..0x6F -> A..O) and code-page OEM keys mapped by the same table - fixed with
  the F-keys; saltests rows, probe row NUM1-NOT-A FAIL -> PASS.
- `spl_base.h` SALHOTKEY example (review SHOULD 1) - comment fixed.
- `keyboard.cpp` VK_F11 / VK_F12 hex comments (review NOTE 4) - fixed.

## New Inbox items (slug - title)

None.
