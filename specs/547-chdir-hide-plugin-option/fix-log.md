# Fix log: 547

## Measured before (0523049f5, Debug x64, hidden desktop, 9 languages, 2 themes)

`chdir547_probe.ps1 -Behaviour` (`probe/result_before.txt`): PASS 59, FAIL 55.

- Disk and archive: the box is visible and disabled; field ends at 52 px, box 55-75, buttons 89-112, client 392x127.
- Registry Editor and Folders: visible, enabled, the text fits in every language (145 of 159 px English, 174 of 227 px Spanish).
- It works: `C:\Windows` in a key with a subkey of that name goes to the disk (clear) or to the subkey (ticked); after a refused path the
  dialog comes back with the tick. So the plug-in's panel has no defect; the item's one unmeasured claim is confirmed.

## Decisions

- The buttons move by the height of the row (23 px), not to the top of the box: that would leave 3 px under the field.
- The layout is changed at run time, `lang.rc` is untouched: no `.slt` refresh.
- The hidden box is also disabled: the access key of a hidden control can still work.
- No header with saltests: the only rule is one subtraction of two measured edges; the probe checks its result on the real dialog.
- The active panel is asked at every opening (FR-004). Reachable: a plug-in that refuses the new path and then the old one drops the panel to
  the disk and the dialog comes back (`fileswn2.cpp`, `ChangeToRescuePathOrFixedDrive`, `CHPPFR_INVALIDPATH`).

## Tried and dropped

- Rows that switched the active panel by a posted Tab while the dialog is open: the panel does not switch then, so the situation does not exist.
  Replaced by row LEAVES (policy `DisableRegistryTools`), which runs only in Windows Sandbox because it changes a system policy.
- Undelete on the host needs administrator rights ("Error opening volume"): not driven. FTP, SFTP and portable devices need a server or a
  device: not driven. All of them take the same `Is(ptPluginFS)` path as the two measured ones.

## Attempts

1. The row removed first in `WM_INITDIALOG`: right at 100 % (114 PASS), 36 FAIL at 150 % and 200 % (space 25 instead of 21 px, 36 instead of 28):
   `ChangeToIconButton` lowers the browse button to the height of the path field only later.
2. The row removed after `ChangeToIconButton`: PASS at all three.

## Measured after (Debug x64)

| Run | Before | After |
|---|---|---|
| 100 %, 9 languages, 2 themes, behaviour (`result_before.txt`, `result_after.txt`) | 59 PASS, 55 FAIL | 114 PASS, 0 FAIL |
| 150 % layout (`result_scale150.txt`) | - | 108 PASS, 0 FAIL (attempt 1: 36 FAIL) |
| 200 % layout (`result_scale200.txt`) | - | 108 PASS, 0 FAIL (attempt 1: 36 FAIL) |
| Windows Sandbox with row LEAVES (`result_sandbox_before.txt`, `result_sandbox_after.txt`) | 7 PASS, 6 FAIL | 13 PASS, 0 FAIL |

- On a disk and in an archive: client 392x104, buttons 66-89, 14 px above them as under the box. In a plug-in's panel every number is as before.
- LEAVES before: the dialog came back on a disk with the box shown, enabled and ticked, and `C:\Windows` was refused as an incomplete path. Now the
  box is gone and the folder opens.
- `build.cmd`: BUILD SUCCEEDED; `check_encoding.py --strict`: TOTAL: 0; `saltests`: 777684 checks, 0 failed.
- The registry was restored and identical after every run.

## Findings fixed on the way

- (severity 3) A tick acted unseen after the panel had left the plug-in's file system: row LEAVES.

## Not driven

- The scaling changed (or the dialog moved to another monitor) while the dialog is open: needs a second monitor; Windows Sandbox refuses it. A line of the release checklist.

## Review

1. Independent refute-first review (2026-12-24): **no MUST, no SHOULD, four NOTE**. It repeated the probe (114 PASS), the negative control on
   the build before (English and Czech: 17 PASS, 13 FAIL) and the 150 % run (108 PASS), and enumerated the callers (one: `CFilesWindow::ChangeDir`).
   - Scaling changed while the dialog is open is not proven: true, a line of the release checklist. The dialog leaves that to Windows
     like the other dialogs that move controls at the start (`msgbox.cpp`).
   - The access key can be driven by a posted `WM_SYSCHAR`, and row KEYS alone does not prove the hidden key dead: row **ACCESS** added. New
     build: ticks the box in the plug-in's panel, does nothing on a disk. The build before: the same (the box was disabled there), so the
     row guards against a regression, it does not show the defect. The person check of the key is dropped.
   - The closing entries were not there yet: made at the closing.
   After it only the probe changed: 9 languages, 2 themes, behaviour: **115 PASS, 0 FAIL** (`result_after.txt`, the 114 above plus ACCESS);
   the build before, English: 12 PASS, 7 FAIL.
