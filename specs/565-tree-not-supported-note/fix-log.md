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

## Review

### Review 1 (independent, refute-first, on 6d7d94093): no MUST, 3 SHOULD, 4 NOTE

It ran the probe on the build before (27 PASS, 16 FAIL) and after (42 PASS, 1 FAIL: *Registry, focus moved*, see 1), edge cases of its own and an FTP server on this computer (note, box in the
panel and for the key given to the command line: right). All callers of `SelectViewTemplate` read, all 22 texts read: no finding.

| # | Severity | Finding | Done |
|---|---|---|---|
| 1 | SHOULD, 3 | a move right behind a refresh kept the note (3 of 3 with both messages posted at once; 4 of 14 and 3 of 10 in the Registry) | the note remembers its item by name instead of `LastFocus`; new probe row |
| 2 | SHOULD, 3 | in a place without items (Portable Devices without a device) the note never ended and was carried to the next place | ended by the idle part of the main loop; new rows |
| 3 | SHOULD, 2 | there it stayed after another view was chosen | `SelectViewTemplate` ends it and writes the line; new rows |
| 4 | NOTE, 4-5, older | one refresh of `HKEY_CURRENT_USER` started 269 to 629 refreshes | corrected, see below |
| 5 | NOTE, 1 | a duplicated tab has no note | as decided (nothing on a change of tabs) |
| 6 | NOTE, 1 | the spec of 454 said that Alt+1 shows nothing there | one sentence added |
| 7 | NOTE, 1 | in an empty place a plug-in may choose its view after the listing | the line is written again when the note settles |

## Findings fixed on the way

**One refresh of a root in the Registry plug-in started hundreds of them** (severity 4-5, review 1). The change monitor (`chmon.cpp`) waits on `RegOpenKeyEx(HKEY_CURRENT_USER, "")`, which is
the predefined handle itself; Windows renews that handle for every opening by an empty name in the same process, and that signals the wait. A script with the same calls: 20 of 20 for
`HKEY_CURRENT_USER` and for `HKEY_LOCAL_MACHINE`, by the opening alone, without the closing. The old counter-measure (`IgnoreNextRootChange`) ignored one signal and lost the race. Now a root is
read by its predefined handle, not opened and not closed (`OpenPanelKey` / `ClosePanelKey`, `fs2.cpp`), and the counter-measure, which could also swallow a real change, is gone.

| Processor time in the 4 s after one refresh of `HKEY_CURRENT_USER` | |
|---|---|
| before (two builds without the correction) | 0.92 s, 2.25 s |
| after | 0.02 s (three runs) |

A key made and removed in `HKEY_CURRENT_USER` by another program still appears and goes away by itself (new row).

## After review 1

Probe with 8 new rows: the build before 28 PASS, 22 FAIL; the first version of this feature 46 PASS, 4 FAIL (exactly findings 1, 2, 3 and 4); corrected 51 PASS, 0 FAIL in English and 50 PASS, 0 FAIL in
Czech (before the last row, *a change by another program*, was added). `build.cmd` and `build.cmd portable` (Debug): BUILD SUCCEEDED; encoding guard TOTAL: 0.

Wrong turn: one probe run measured the old program - `Select-Object -First` had cut the build off before its end; found by the time stamps, the build repeated. That run is the row of the first version above.
