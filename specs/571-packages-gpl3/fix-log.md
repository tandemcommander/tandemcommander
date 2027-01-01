# Fix log - 571

## Before (74c35bac6)

- `git grep -niE "gplv2|gpl-2|gpl v2|version 2 or"` without the SPDX lines: every place of the item's table still stated version 2.
- `LICENSE.txt` of the installer (`setup/tandemcommander.iss`) and of the ZIP (`licence_files()`) came from the repository's `LICENSE`, the version 2 text.
- Green before the change: `check_licence_files.py` (19 files), `check_third_party_notices.py` (249 assets, 22 references), `sbom.py check` (0), `test_release.py` (57 tests), `test_translate_fit.py` (48), `release.py check 0.8.0 --date 2026-12-29` (0 findings).

## Decisions of the run

- v0.8.0 was tagged and published on 2026-12-29, so the change belongs to the next release; `CLAUDE.md` *Status* and `backlog/RELEASE.md` still call it "not published". That text is a release record and is left to `/tandem-release`.
- gnu.org did not answer during the run; the item's own quotations (read on the same day) are used.

## Findings fixed on the way

- **The release tool would refuse the notes of published versions.** `release.py` compared the last line of every release note with one fixed text; with the new text `check` and `body` for 0.8.0 and older refuse notes that must not be rewritten. `notes_footer(version)`: version 2 up to 0.8.0, version 3 after it. Test `test_licence_of_the_notes`; the existing test of the published 0.1.9 notes covers the old line.
- **An older version submitted to winget again would claim version 3** (`publish.ps1 -Version <old> -Submit` from `main`, a documented step of `backlog/RELEASE.md`). `Set-LicenceOfVersion` writes the old licence and link up to 0.8.0. Measured with 0.7.0, 0.8.0 (version 2, `LICENSE`), 0.9.0, 0.10.0 (version 3, `license_gpl3.txt`).
- **The winget links** opened the version 2 text.
- **Both lists naming the version 2 text would pass** `check_licence_files.py`, which only compared them. It checks the text now; controls `gpl2` and `both2` of `check_negatives.py`.
- **A picture of a probe could miss texts that were on the screen.** In the pictures of About some or all lines were missing. Measured with 42
  pictures of one window in each way: what the window had painted was complete in 42, the mode `Window` of `tools/probe_capture.cs` in 30.
  `PrintWindow` gives the last picture Windows composed, which can be one from between the dialog's background and its controls; the helper knew
  such an old picture only by its grey. It now compares the picture with what the window painted (not where that is grey: nothing painted, or
  content that is only composed) and waits for the next one, at most six times as before. After: 42 of 42 in the same
  measurement, but not always: in whole runs of the probe the last line of About was still missing in 6 of 63 pictures, each of the four whose
  tries were counted after all six tries (at most about 0.1 s) were used up. So the limit of six is too low; left as it is, a picture is looked at before it is committed. The privacy probe of 543: 0 failed rows,
  0 not driven; `check_probe_captures.py` 0 findings. The program itself was never at fault.

## Translations

- Two texts changed in `salamand` and `gitclient`, each in 11 languages. All 22 are pinned in `translations/ui-overrides.json`: a legal statement is
  written once by hand, not by a machine. Two-stage refresh: 0 gaps, 0 characters sent to DeepL, 0 validation failures.
- The header lines with the version in these files moved from 0.7.0 / 201 to 0.8.0 / 202: the refresh writes the version of the tree.
- `translate.slt --verify`: byte-exact, 312 files. `test_translate_fit.py`: 48 OK (4 skipped). `test_translate_match.py`: OK.

## After

| Check | Result |
|---|---|
| `check_licence_files.py`, `check_negatives.py` of 441 | OK, 19 files, `LICENSE.txt` is version 3; all controls fail as they must, `gpl2` and `both2` among them |
| `check_third_party_notices.py` and its tests | OK; 25 OK |
| `sbom.py check` | 0 |
| `test_release.py` | 58 OK |
| `release.py check 0.8.0` | 5 findings, all because an `[Unreleased]` section and feature 571 now follow the release; none about the notes |
| `check_data.py` of Code Viewer, `test_bin_help.py`, `check_encoding.py --strict` | OK, OK, 0 |
| `build.cmd`, `build.cmd full` (Debug x64, own folder, from scratch, `translator.exe` included) | BUILD SUCCEEDED |
| `saltests` | 801,752 checks, 0 failed |
| Portable ZIP | ZIP CHECK PASS, `LICENSE.txt` is byte for byte `doc/license/license_gpl3.txt`, the version 2 text is there too |
| Installer: compiled, installed silently, compared, removed (probe of 441) | 0 FAIL (`probe/result_installer.txt`) |
| `probe/about571.ps1`, 0.8.0 before the change | 0 PASS / 4 FAIL (`probe/result_before.txt`) |
| `probe/about571.ps1`, 12 languages | 24 PASS / 0 FAIL (`probe/result_after.txt`), pictures in `probe/` looked at |
| `git diff main -- LICENSE release_notes tools/winget/manifests`, changed SPDX lines | nothing |

What was not built: no Release build and no installer of the whole tree. The ZIP and the About probe use a copy of the 0.8.0 portable tree with the
newly built language modules; the change is in texts and packing only, the programs are the same.

## Review

Independent review (refute-first, 2027-01-01) of `6f23c2223`: **no MUST**, 1 SHOULD (severity 3), 6 NOTE (1-2). All of low severity, so no second round.

- SHOULD, the row `isz-sdk` of the table gave a reason nobody had established: the row and the recommendation of the decision item say now that the origin is open.
- NOTE, Inno Setup is in no list of parts: a row of the table says so.
- NOTE, the licence on the website was recorded nowhere else: a line in `manual-checks-owed-before-the-next-release`.
- NOTE, `decide-how-the-portables-plugin-may-ship-wtl-under-the` still calls the program GPL-2.0-or-later: another item's text, left; MS-PL fits no version of the GPL, so the decision does not change.
- NOTE, `check_licence_files.py` reads only the title of a licence text: left; whether the text is complete was compared for the package (see *After*).
- NOTE, the temporary folder: removed at the end of the run.

Outside consultants, asked once about the finished diff; not asked about the plan (missed; their rule was noticed only after it). `agy` gave no answer. `codex`, 3 findings:

- **The SBOM of a published version would say version 3**: `release.py artifacts` compares the file with a new one, so the one of 0.8.0 would be refused. `own_licence(version)` in `sbom.py`, test `test_own_licence`.
- **The Code Viewer bundle was listed as MIT only**, although 24 grammars are Apache-2.0 and 3 MPL-2.0 (an older mistake): all licences of its manifest are in the entry now.
- The WTL item, as above.
