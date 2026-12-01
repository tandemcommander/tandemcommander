# Closing report - 441-installer-licence-texts
Backlog item: the-installer-ships-7-zip-without-the-lgpl-text-the-notices - The installer ships 7-Zip without the LGPL text the notices promise
Outcome: closed

## What changed

- `setup/tandemcommander.iss` `[Files]`: five entries install the portable ZIP's licence set from the
  repository sources - `LICENSE.txt` (the GPL text), `doc\third_party.txt`, `doc\license\*.txt`,
  `doc\license\license_lgpl21.txt` (7-Zip's `copying.txt`) and `doc\license\7zip_license.txt` (7-Zip's
  `License.txt`), `Flags: ignoreversion`. Inno's uninstall log removes them and the folders. Nothing else
  of the script changed (no `[InstallDelete]`, AppId, privileges or Restart Manager change).
- `tools/portable/make_portable_zip.py`: the licence entries are one function, `licence_files()`; the ZIP
  is unchanged (same names, same bytes as the published 0.4.0 ZIP).
- `tools/check_licence_files.py` (new), run by `build.cmd` after the other guards: the installer's licence
  entries must be exactly `licence_files()` and unconditional; it reads the script as ISPP does (line
  continuations, `#if`, `//` comments, ISPP blanks).
- `PRIVACY.md` *Installing and uninstalling*: the installer copies the program files and their licence
  texts (`LICENSE.txt` and the `doc` folder); uninstalling removes them.
- `architecture/12-project-reference.md`: a *Licence texts (feature 441)* paragraph.

**CHANGELOG entry** (the tree has no `## [Unreleased]` section - 0.4.0 is tagged; for the maintainer to
add to the next version's section):

```text
- **The installed program now carries the licence texts its notices promise** (feature 441).
  - **Before:** the installer installed no licence text: the GPL was only shown on the wizard's licence page, and 7-Zip (used by the 7-Zip plug-in, GNU LGPL 2.1) came without the LGPL text and 7-Zip's own licence that `doc\third_party.txt` says are included. Only the portable ZIP carried them.
  - **Now:** the installation folder holds `LICENSE.txt` (the GPL) and a `doc` folder with the third-party notice and every licence text the portable ZIP carries, among them the LGPL 2.1 and 7-Zip's licence; an update adds them, uninstalling removes them.
  - **Limitation:** the notice still refers to a few licence texts that are only in the source code (WebView2, md4c, the Apache 2.0 text of some Code Viewer grammars).
```

## Measurements (before / after, commands)

Probe `specs/441-installer-licence-texts/probe/installer_licence_probe.ps1` through
`tools\run_on_hidden_desktop.ps1` (compiles a copy of the script with its own AppId / AppName, no
`[Icons]` / `[Run]`, `SourceDir=<repo>\setup`; silent per-user install into `%TEMP%\tc441_inst`; checks;
silent uninstall):

| Run | Result |
|---|---|
| before (script of 9ea05478) | L1 FAIL (0 of 9 licence files), L2 FAIL - 2 FAIL |
| after | C0 L4 L1 L2 L3 U1 U2 R1 PASS - 0 FAIL |
| upgrade (old build installed, new over it) | L0 + all PASS - 0 FAIL |
| negative: old script | L1, L2 FAIL |
| negative: LICENSE entry `uninsneveruninstall` | U1 FAIL |
| negative: a missing source | C0 FAIL (ISCC: "Source file ... does not exist. Compile aborted.") |

Portable ZIP after the refactor: `make_portable_zip.py` OK, `zip_check.py` `ZIP CHECK: PASS`, licence
entries equal in names and bytes to the published 0.4.0 ZIP.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`
- `.\build.cmd` -> `check_licence_files: OK - 9 licence files, ...`, `BUILD SUCCEEDED`
- `saltests`: not run - no core or `src/common` change
- `python specs/441-installer-licence-texts/probe/check_negatives.py` -> `NEGATIVES: PASS` (28 rows, each
  new row failing on the guard before its fix)
- `python tools/portable/test_dist_summary.py` 11 OK; `python tools/release/test_release.py` 50 OK
- Probe `result_after.txt` 0 FAIL
- Not run: `setup\build_setup.cmd` (it would overwrite the published 0.4.0 installer in `setup\output`);
  the probe compiles the same script with the same ISCC.

## Reviews (findings and what was done)

Eight independent refute-first reviews; MUST 0 in every review. Review 4: one SHOULD (the guard's ISPP
line joining too broad) - fixed. NOTEs: review 1 - the two lists could drift (guard added), the notice
points at unshipped texts (Inbox), probe time (fixed); reviews 2, 3, 5, 6, 7 - ways the guard could be
fooled (field order, conditional entries, ISPP `#if` / `# ifdef`, continuations, blanks, version limits,
`sharedfile`, 8.3 short names, `//` comments, FF / VT, `..\build\..`) - all fixed, each with a control
row; review 8 - one NOTE without change (a non-dedicated install folder). Details: `fix-log.md` *Review*.

## Owed to a person (the lines added to the release checklist)

None added. For the maintainer: add the CHANGELOG entry above to the next version's section; look over
the `PRIVACY.md` *Installing and uninstalling* wording.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- The two licence lists (installer, ZIP) could drift silently - `tools/check_licence_files.py` in
  `build.cmd` (review 1, sev 3), hardened in reviews 2-7.
- The probe's uninstall time read 0,0 s - measured from the start of the uninstaller (review 1, sev 1).

## New Inbox items (slug - title)

- the-third-party-notice-points-at-licence-texts-that-neither - The third-party notice points at licence texts that neither package ships
