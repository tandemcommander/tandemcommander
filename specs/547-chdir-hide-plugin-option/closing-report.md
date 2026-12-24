# Closing report - 547-chdir-hide-plugin-option
Backlog item: change-directory-hides-the-plug-in-option-where-it-does - Change Directory: hide "Send path directly to plugin" where it does nothing
Outcome: closed

## What changed

- *Change Directory* shows *Send path directly to plugin* only when the active panel shows a plug-in's file system. On a disk and in an archive the
  check box is hidden and disabled, the buttons move up by its row and the dialog is lower by the same height.
- The panel is asked at every opening of the dialog, also when it comes back after a path that could not be opened.
- The manual page of the dialog says when the check box is shown.
- Sources: `src/dialogs.h`, `src/dialogs3.cpp`, `src/fileswn3.cpp`, `help/src/hh/salamand/dlgboxes_chdir.htm`. No text of the program, no setting
  and nothing of the plug-in interface changed.

### CHANGELOG entry (no `[Unreleased]` section exists - for the maintainer to add)

- **Change Directory offered an option that did nothing** (feature 547): on a disk and in an archive the dialog (Shift+F7) showed the check box
  *Send path directly to plugin* greyed out. Now it is shown only in a panel with a plug-in's file system (Registry Editor, FTP, ...),
  where it works as before; elsewhere the dialog is smaller. Also, when a plug-in gives up its path and the panel falls back to a disk, a tick
  made before no longer makes the program refuse a disk path.

## Measurements

| Probe `chdir547_probe.ps1` | Before | After |
|---|---|---|
| 100 %, 9 languages, both themes, behaviour | 59 PASS, 55 FAIL | 115 PASS, 0 FAIL (row ACCESS added after the review) |
| layout of 150 % / 200 % | - | 108 PASS, 0 FAIL each |
| Windows Sandbox with the fall back to the disk (LEAVES) | 7 PASS, 6 FAIL | 13 PASS, 0 FAIL |

The commands are in `quickstart.md`, all numbers in `fix-log.md`, before and after in `probe/shots_before_after.png`.

## Checks

`build.cmd`: BUILD SUCCEEDED. `saltests`: 777,684 checks, 0 failed. `check_encoding.py --strict`: TOTAL: 0 finding(s). The registry was restored and
identical after every run.

## Reviews

One, without a MUST or a SHOULD; four notes: one row added to the probe (ACCESS) for two of them, one is the person check below, one was this closing.

## Maintainer decisions

Hidden where it does nothing, shown only for a plug-in's file system; one feature, never split: followed. The stop limits of ten are a decision about
the procedure, marked so in the spec; no limit was reached.

## Owed to a person

- One check added to `manual-checks-owed-before-the-next-release`: the display scaling changed while the dialog is open.
- The CHANGELOG entry above.
- Not driven, the same code as the measured file systems: Undelete (administrator rights), FTP, SFTP and portable devices.

## Findings fixed on the way

- (severity 3) A tick acted unseen after the panel had left the plug-in's file system.

## New Inbox items

None.
