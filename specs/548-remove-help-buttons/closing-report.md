# Closing report - 548-remove-help-buttons
Backlog item: help-buttons-lead-nowhere-because-no-manual-is-shipped - Help buttons and commands lead nowhere: the program ships no manual
Outcome: closed

## What changed

- No dialog, property sheet, message box, menu, tool bar, link or key of the program and of its plug-ins leads to the manual; the full list, with what
  became of each place, is `places.md`. The buttons that remain are placed evenly again.
- F1, Shift+F1 and the former help commands open nothing; the mode *What is This?* is gone.
- The plug-in interface is unchanged. Without a help file the help services answer FALSE and show no box (`contracts/help-services.md`).
- `tools/check_help_ways.py` runs in every build and refuses a new way to a manual.
- The language tool is compiled from the sources of the tree in every full build.

### CHANGELOG entry (no `[Unreleased]` section exists - for the maintainer to add)

- **Help buttons that led nowhere are gone** (feature 548): many dialogs of the program and its plug-ins had a Help button, the viewers had Help commands and
  F1 was meant to open the manual - but no manual is shipped and all of it ended in *Unable to find help file*. These buttons, commands and links
  are no longer shown and F1 opens nothing. *About*, the check for a new version and the hints of the dialogs stay. A plug-in of another
  author that installs its own help file can still open it.

## Measurements (before / after)

| What | Before | After |
|---|---|---|
| `probe/help548_probe.ps1`, English | 24 PASS, 41 FAIL | 65 PASS, 0 FAIL |
| the same, German; Czech in the dark theme | - | 65 PASS, 0 FAIL each |
| `probe/dlgdiff548.py`: 2,315 compiled dialogs of 9 languages | 909 with a Help button | 0; only the button is gone, 57 intended differences listed, 0 findings |
| `tools/check_help_ways.py` | 344 places | 0, 21 marked as needed for plug-ins |

7 rows of the probe are NOT DRIVEN: these plug-ins have no configuration window. Commands: `quickstart.md`, `fix-log.md`.

## Checks

`build.cmd full`: BUILD SUCCEEDED. `saltests`: 777,626 checks, 0 failed. `check_encoding.py --strict`: TOTAL: 0 finding(s). `check_iconset.py`: 0 problems.
`translator.exe` built from scratch. The switched-off plug-ins compile. The registry was restored and identical after every run.

## Reviews

Two independent ones and a second opinion of `codex`; `agy` was at its limit. Round 1: a text of the Registry Editor still named the documentation; holes of
the check. Round 2: a hole in the button row of the EXIF window. All corrected, details in `fix-log.md` *Review*.

## Maintainer decisions

Not shown any more in the whole program with its plug-ins; one feature, never split: followed. The stop limits of ten are a decision about the procedure,
marked so in the spec; no limit was reached.

## Owed to a person

- One check added to `manual-checks-owed-before-the-next-release`: the real F1 / Shift+F1, a real scaling, the FTP operation window.
- The CHANGELOG entry above.

## Findings fixed on the way

The seven of `fix-log.md`; the largest (severity 5): `translator.exe` did not compile from scratch since 546, the server's build was red.

## New Inbox items

None.
