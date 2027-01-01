# Closing report - 571-packages-gpl3

Backlog item: distribute-the-packages-under-the-gpl-version-3 - Distribute the installer and portable edition under GPL version 3 or later
Outcome: closed

## What changed

- `LICENSE.txt` of the installation and of the portable ZIP is the GPL version 3 text, from `doc/license/license_gpl3.txt`; the version 2 text stays in both packages.
- About, the Git Client's About (English and 11 translations), `doc/third_party.txt`, both README files, the winget template, the SBOM and the release notes say version 3 or later.
- The source files and the repository's `LICENSE` stay GPL-2.0-or-later. Release notes, winget texts and SBOM made again for a version up to 0.8.0 keep version 2.
- The constitution (4.2.0) and `architecture/04` ask for parts compatible with version 3; every shipped part has a row in `research.md`.
- `CHANGELOG.md` explains the change under *Unreleased*: 0.8.0 is already tagged and published, so the change ships with the next release.

## Measurements

| | Before | After |
|---|---|---|
| `LICENSE.txt` of both packages | version 2 | version 3 (installer compiled, installed and compared; ZIP compared byte for byte) |
| `probe/about571.ps1` | 0 PASS / 4 FAIL | 24 PASS / 0 FAIL in 12 languages |
| Places that state version 2 for the program or a package | all places of the item | none shipped |

## Checks

- `check_encoding.py --strict` 0; `check_licence_files.py` OK (19 files), its negative controls fail as they must; `check_third_party_notices.py` OK; `sbom.py check` 0, its tests 17 OK; `test_release.py` OK (58).
- Debug x64 `build.cmd full` from scratch in a folder of its own: BUILD SUCCEEDED, `translator.exe` included; `saltests` 801,752 checks, 0 failed.
- Translations: 0 gaps, `slt --verify` byte-exact (312 files), `test_translate_fit.py` OK.
- Not done: a Release build. The ZIP and the About probe used the 0.8.0 portable tree with the new language modules.

## Reviews

One independent review: no MUST, 1 SHOULD and 6 NOTE of severity 1-3, corrected or answered in `fix-log.md`. The consultant `codex` found that the SBOM of a published version would say version 3 (corrected); `agy` gave no answer.
They were asked about the diff only, not about the plan.

## Owed to a person

One line in `manual-checks-owed-before-the-next-release`: the licence named on the website.

## Findings fixed on the way

Version rule of the release notes, of winget and of the SBOM; winget links; `check_licence_files.py` reads the text; the licences of the Code Viewer bundle in the SBOM; old pictures taken by `tools/probe_capture.cs`
(improved, its limit of six tries is still too low now and then: `fix-log.md`).

## New Inbox items

- `decide-the-terms-of-md5-isz-sdk-and-twain-header` - Decide about the terms of MD5 by RSA, the ISZ SDK and the TWAIN header

## Left behind

Nothing: `%TEMP%\tc571` and the scratch files were removed; nothing was written to the root of a drive or to the registry of the maintainer's copy.
