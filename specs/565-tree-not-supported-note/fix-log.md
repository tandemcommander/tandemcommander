# Fix log - 565-tree-not-supported-note

Backlog item `alt-1-says-nothing-where-the-tree-view-is-not-supported`. All four maintainer decisions are followed.

## Before (main at 9d00d893e, portable Debug build, hidden desktop)

`probe/notree565_probe.ps1`: 25 PASS, 17 FAIL - no box in a ZIP archive and in the Registry for Alt+1 (panel, command line) and the menu commands; no note after a tree goes there.
The rows that pass are the ones about silence and about the view itself.

Wrong turn: the first two runs lost lines of the seam's dump, because the probe read the file without sharing it for writing. Corrected in the probe.

## After

Built with `build.cmd full` and `build.cmd full portable` (Debug x64): BUILD SUCCEEDED twice. The probe on the build after, each run with a new data folder:

| Run | Result |
|---|---|
| English, first | 41 PASS, 2 FAIL - both in the probe (below) |
| Czech, first | 41 PASS, 2 FAIL - the same two rows |
| English, corrected probe | 43 PASS, 0 FAIL |
| Czech, corrected probe (texts read from `translations/czech/salamand.slt`) | 43 PASS, 0 FAIL |

The two rows: *Alt+1 once more* ran into the window menu that the row before it (new: the character after the box is not swallowed) had left open - it is
closed with `WM_CANCELMODE` now. *Focus stays in the command line* asked for something a person cannot reach: `EditWindowSetDirectory()` disables the command
line in an archive and in the Registry and gives the focus to the panel first. The row now checks that, and the key is posted to the command line only to run
its handler. A command line with the focus and without a disk exists on FTP, SFTP and portable devices: not driven, owed to a person.

The pictures of the box and of the note were looked at and not committed (they show a path of the maintainer's profile).

NOT DRIVEN: a real phone, FTP / SFTP; the note in a file system without any item (no `..`); the `CanCloseButInEndSuspendMode` part of the start's condition.

## Checks

- `python tools/check_encoding.py --strict`: TOTAL: 0 finding(s)
- `saltests.exe`: 794598 checks, 0 failed
- `python tools/test_translate_fit.py`: 46 tests, OK; `python -m translate.menukeys`: 0 finding(s)
- `src/common/` and `src/vcxproj/` are not changed: no `translator.vcxproj` rebuild

## Translations

Module `salamand`, 2 new strings, 11 languages, both written by hand as pins (`_feature_565` in `translations/ui-overrides.json`) with the names of the views
the module already uses. Dry run: 2 gaps in every language, nothing else. Real run: 0 validation failures, 2 rows a language in `.slt` and `.origin`, 1,529
DeepL characters (the merge asks DeepL also for texts that a pin then replaces). `translate.slt --verify`: 312 files, round trip byte-exact. All 22 texts read back.
