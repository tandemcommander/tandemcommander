# Fix log - 441-installer-licence-texts

Backlog item `the-installer-ships-7-zip-without-the-lgpl-text-the-notices` (source review:428, finding B4
of `specs/428-portable-build/fix-log.md`). No maintainer decisions on the item.

## Measurement at 9ea05478 (main, before any change)

- `setup/tandemcommander.iss` `[Files]`: two entries, both from `..\build\tandemcommander\Release_x64`
  (the exe, then the whole tree `*` with `Excludes: "*.pdb,*.lib,*.exp"`).
- The Release tree (`ls` / `find -iname '*licen*' -o -iname '*copying*' -o -iname 'third_party*'`): no
  `LICENSE`, no `doc` folder, no LGPL or 7-Zip text; only `iconsets/fluent/LICENSE-fluent.txt`.
- `setup/license.txt` is byte-equal to `LICENSE` (`cmp`), used only as `LicenseFile=` (the wizard page).
- `tools/portable/make_portable_zip.py` adds `LICENSE.txt`, `doc/third_party.txt`, `doc/license/*.txt`,
  `doc/license/license_lgpl21.txt` (= `src/plugins/7zip/7za/DOC/copying.txt`) and
  `doc/license/7zip_license.txt` (= `.../DOC/License.txt`).
- Consumers of the installed file list: the installer's `[Code]` removes two named stale files only
  (features 080, 087); `src/` does not refer to `doc\` or `LICENSE.txt` in the installation folder
  (grep of `third_party` / `doc\license` - hits are unrelated texts); `tools/release/release.py` and
  `tools/portable/dist_summary.py` read only the version / output name of the script.

## Probe

`probe/installer_licence_probe.ps1`: compiles a copy of the installer script under
`%TEMP%\tc441_inst` (own `AppId` `{6B0E5C2A-4E1D-4C1B-9A41-000000000441}`, own `AppName`, no `[Icons]` /
`[Run]` entries, `SourceDir=<repo>\setup`), installs it silently per user (`/VERYSILENT
/SUPPRESSMSGBOXES /NORESTART /CURRENTUSER /DIR=...`), checks, uninstalls silently. Rows C0 (compile),
L4 (install exit 0), L1 (9 expected licence files, byte-equal; list written out in the probe), L2 (the
installed set = `make_portable_zip.licence_files()`), L3 (7za.dll installed), U1 (licence files and
`doc` gone after uninstall), U2 (uninstall entry gone), R1 (HKCU\Software\Tandem Commander unchanged -
hash of `reg export`).

Probe fixes while writing it: `$lines` overwrote the log list `$Lines` (PowerShell names are
case-insensitive); python's stderr under `$ErrorActionPreference='Stop'` threw - the ZIP-set query
is now a script file with stderr to a file.

Run (PowerShell, hidden desktop):
`powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\441-installer-licence-texts\probe\result_before.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\441-installer-licence-texts\probe\installer_licence_probe.ps1 -Label before"`

**Before** (`result_before.txt`, the script of 9ea05478): C0 PASS (ISCC 4.0 s), L4 PASS, **L1 FAIL -
all 9 missing**, **L2 FAIL** (no `licence_files()` yet, 0 installed), L3 PASS, U1 PASS, U2 PASS,
R1 PASS - `SUMMARY before: 2 FAIL`.

## Analyze

Pass 1: E1 (MEDIUM) FR-006 had no verification -> T003 checks the script diff; E2 (MEDIUM) the CHANGELOG
entry had no task -> T011; C1 (LOW) T009 is a read-only check - accepted. Pass 2: 0 CRITICAL, 0 HIGH.

## Implementation

- `tools/portable/make_portable_zip.py`: the licence entries moved into `licence_files()`; `main()` uses
  it and appends `README-portable.txt` (the same entries; the ZIP's entries are sorted anyway).
- `setup/tandemcommander.iss` `[Files]`: five entries after the Release tree (LICENSE as LICENSE.txt,
  `doc\third_party.txt`, `doc\license\*.txt`, the two 7-Zip texts renamed), `Flags: ignoreversion`, a
  feature-441 comment. `git diff` of the script: only these 10 lines (FR-006).
- `PRIVACY.md` *Installing and uninstalling*: the installer copies the program files and their licence
  texts (`LICENSE.txt` and the `doc` folder); uninstalling removes the program files, the licence texts
  and the uninstall entry.
- No `## [Unreleased]` section in `CHANGELOG.md` (0.4.0 is tagged): the entry is in `closing-report.md`
  for the maintainer (SKILL step 8.5).
- Manual: `help/.../introduction_license.htm` is the GPL text itself - no change.

## After (probe, hidden desktop)

| Run | Script | Result |
|---|---|---|
| `result_after.txt` | the branch | C0 L4 L1 L2 L3 U1 U2 R1 PASS - **0 FAIL** (9/9 licence files, byte-equal; ZIP set 9 = installed 9) |
| `result_upgrade.txt` (`-UpgradeFrom` the script of 9ea05478) | old build installed, then the branch's over it | L0 PASS (old: 0 licence files), then all PASS - **0 FAIL** |
| `result_negative.txt` (`-Iss` the script of 9ea05478) | negative control | **L1 FAIL** (9 missing), **L2 FAIL** - 2 FAIL |
| `result_negative_uninstall.txt` (LICENSE entry with `uninsneveruninstall`) | negative control of U1 | **U1 FAIL** (LICENSE.txt left) - 1 FAIL |
| `result_negative_missing.txt` (`..\doc\third_party_missing.txt`) | FR-008 | **C0 FAIL**: `Source file ... does not exist. Compile aborted.` (ISCC exit 2) |

The probe got `-UpgradeFrom` (acceptance scenario 3) and the ISCC call under `Continue` (its stderr
threw under `Stop` in the first FR-008 run).

## Portable ZIP (T006)

`python tools/portable/make_portable_zip.py build/tandemcommander/Release_x64_portable %TEMP%/tc441_zip/p.zip`
-> OK (626 files); `python specs/428-portable-build/probe/zip_check.py` -> `ZIP CHECK: PASS` (Z1-Z7).
Its `LICENSE.txt`, `README-portable.txt` and `doc/` entries: the same 10 names and the same bytes as the
published `setup/output/tandemcommander-0.4.0-x64-portable.zip`.

## Checks

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`
- `.\build.cmd` -> `BUILD SUCCEEDED` (no C++ change; saltests not needed - no core / `src/common` change)
- `python tools/portable/test_dist_summary.py` -> 11 tests OK; `python tools/release/test_release.py` -> 50 tests OK
- The real `setup\build_setup.cmd` was not run: it writes `setup\output\tandemcommander-0.4.0-x64-setup.exe`,
  the published 0.4.0 installer. The probe compiles the same script (only `AppId`, `AppName`, `[Icons]`,
  `[Run]` and `SourceDir` differ) with the same ISCC.

## Translations

No UI string, menu or dialog changed - no `.slt` refresh.

## Review

### Review 1 (independent, refute-first)

No MUST, no SHOULD. The reviewer re-ran the probe (0 FAIL) and its own negative controls in
`%TEMP%\tc441_rev` with another AppId: a dropped 7zip_license.txt line -> L1 + L2 FAIL; an extra file
in `doc\` -> L2 FAIL (L2 catches extras too); LICENSE.txt from another source -> L1 FAIL (differ).
Callers checked: the installer's other sections, `src/`, `release.py`, `dist_summary.py`, the packer.
NOTEs:

1. *The two lists can drift apart* (the installer's entries and `licence_files()`; only the probe
   compares them, nothing runs it during a build) - severity 3, **fixed here**: new guard
   `tools/check_licence_files.py`, run by `build.cmd` after the other guards. It reads every `[Files]`
   entry not under `..\build\` (installed name from DestDir / DestName, wildcards expanded), and requires
   the names and sources to be exactly `licence_files()`'s and every source to exist. Negative controls
   `probe/check_negatives.py` (as-is exit 0; drop / extra / another source / renamed LGPL -> exit 1, each
   variant asserted to change the script): `NEGATIVES: PASS`. `.\build.cmd` prints
   `check_licence_files: OK - 9 licence files, ...` and `BUILD SUCCEEDED`. This replaces the spec's
   "no new build-time check" clarification (updated).
2. *The notice still points at files neither package ships* (WebView2 `LICENSE.txt`, md4c `LICENSE.md`,
   and - found while checking it - the Apache 2.0 text of 24 shipped grammars and the Code Viewer's
   licence manifest) - pre-existing, a change of what both packages ship, severity 6 -> Inbox item
   `the-third-party-notice-points-at-licence-texts-that-neither` (source review:441).
3. *U1 printed "after 0,0 s"* (Start-Process -Wait already waited for the uninstaller's copy) - severity
   1, **fixed**: the stopwatch starts before the uninstaller; `result_after.txt` now says 1,1 s, 0 FAIL.

### Review 2 (independent, refute-first; covered the fixes of review 1)

No MUST, no SHOULD. Probe re-run `rev2`: 0 FAIL. Guard: no false failure found (run from another
folder, `OPENSAL_BUILD_DIR` set, `python -I` with a bad `PYTHONPATH`, CRLF / BOM copy, lower-case keys).
NOTEs, all **fixed here**:

1. (sev 2) The guard missed differences written unusually: an entry with `DestDir` before `Source`;
   a licence entry with `Tasks:` (or Components / Check / Languages); inside `#ifdef SIGN`; the
   wildcard with `Excludes:`. Now: entries are chosen by the parsed `source` field in any order; a
   licence entry inside an ISPP `#if`, with Tasks / Components / Check / Languages / Excludes /
   Before- / AfterInstall, or with a flag that makes it conditional or keeps it at uninstall
   (`uninsneveruninstall`, `onlyifdoesntexist`, `skipifsourcedoesntexist`, `dontcopy`, `external`,
   `onlyifdestfileexists`, `recursesubdirs`, `deleteafterinstall`) is refused. `check_negatives.py`
   gained the rows order / tasks / ifdef / exclude / keep - all exit 1: `NEGATIVES: PASS` (11 rows).
2. (sev 1) `glob` skipped dot-names that Inno's `*.txt` and the packer's `os.listdir` include: the
   wildcard is now expanded with `os.listdir` + `fnmatch` (case-insensitive), as the packer does. Not
   driven by a row (it would need a dot-file in `doc/license/`); read in the code.
3. `architecture/12-project-reference.md` did not name the guard: a *Licence texts (feature 441)*
   paragraph next to the portable edition's guards.

After the fixes: `.\build.cmd` -> `check_licence_files: OK - 9 licence files ...`, `BUILD SUCCEEDED`;
encoding guard `TOTAL: 0 finding(s)`; probe `result_after.txt` 0 FAIL.

### Review 3 (independent, refute-first; covered the fixes of review 2)

No MUST, no SHOULD. Probe re-run `rev3`: 0 FAIL; `check_negatives.py` 11 rows PASS; no false failure of
the guard on the current script (`#ifdef SIGN` in `[Setup]`, `#define` lines, `//` comments - ISCC 7.0.2
treats `/* */` as an error). Five NOTEs, ways it still passed while the sets differ, each proved with
ISCC on scratch scripts - all **fixed here**:

1. (sev 2) An ISPP line continuation (a line ending in a backslash) hid `Tasks:` on the next line ->
   the guard joins continued lines first (`logical_lines`).
2. (sev 2) `# ifdef` with a space -> `#\s*if` / `#\s*endif`.
3. (sev 1) `MinVersion` / `OnlyBelowVersion` not refused -> added to the refused keys.
4. (sev 1) the flag `sharedfile` not refused -> added.
5. (sev 1) Inno's `*.txt` also matches a file by its 8.3 short name (`longname_d.txtold` ->
   `LONGNA~1.TXT`), the packer does not -> the guard reports such a file (`GetShortPathNameW`).
   `D:` (the repository) keeps no short names today.

`check_negatives.py`: new rows span / hashsp / onlybel / minver / shared (exit 1 each) and `short`
(a temporary tree on `%TEMP%`, driven: `LONGNA~1.TXT` reported) - `NEGATIVES: PASS` (17 rows).
`installer_set()` takes the setup folder as a parameter for that row. After the fixes: `.\build.cmd`
-> guard OK, `BUILD SUCCEEDED`; encoding guard `TOTAL: 0 finding(s)`; probe `result_after.txt` 0 FAIL.

### Review 4 (independent, refute-first; covered the fixes of review 3)

No MUST. Probe re-run `rev4`: 0 FAIL; guard OK; `check_negatives.py` 17 rows PASS; `.\build.cmd` guard
OK + `BUILD SUCCEEDED`. One **SHOULD** (sev 2), **fixed**:

- `logical_lines` joined every line whose stripped text ended in a backslash. ISPP (measured by the
  reviewer with ISCC 7 and `#expr SaveToFile`) continues a line only when it ends in a space or tab
  followed by a backslash, nothing after it: `; note \` joins, `; see ..\doc\license\`,
  `DestDir: {app}\sub\` and `; note \   ` do not. So a comment ending in a path hid the next
  (extra) entry - the reviewer's installer probe copy showed L2 FAIL (10 installed) while the guard said
  OK - and a comment ending in a path before the `doc\license\*.txt` line made the guard fail a correct
  build. Now `CONTINUED = [ \t]\$` on the raw line. New rows `hidepath`, `hidesp` (exit 1) and
  `pathok` (exit 0): `NEGATIVES: PASS` (20 rows).

NOTEs (no change): the short-name check is safe (returns '' outside Windows or when
`GetShortPathNameW` fails; a path over MAX_PATH skips it, the probe's L2 would catch such a file);
`#\s*if` does not match `#include` / `#insert` / Pascal `#13#10`; ISPP's `#pragma spansymbol` is not
modelled (exotic; the probe's L2 would catch what it hides).

After the fix: `.\build.cmd` -> guard OK, `BUILD SUCCEEDED`; encoding guard `TOTAL: 0 finding(s)`;
probe `result_after.txt` 0 FAIL.

### Review 5 (independent, refute-first; covered the fix of review 4)

No MUST, no SHOULD. The reviewer compared `logical_lines` with ISPP's own output (`#expr SaveToFile`,
`/O-`) on LF and CRLF scratch scripts: agreement for space / tab + backslash, `..\doc\`, `\`, a
backslash followed by a space, chains, continuations inside quotes, `//` comments, a trailing CR; for
the real script the guard's `[Files]` entries equal ISPP's. The rows hidepath / hidesp / pathok fail
on the guard of HEAD~1 as they should. Probe `rev5` 0 FAIL; on main's script 2 FAIL (L1, L2). NOTEs
(sev <= 1), all **fixed here**:

1. a continuation line of only a tab and a backslash: ISPP drops a line's leading whitespace before the
   test, so it ends the continuation; the guard kept joining (hid the next entry);
2. ISPP drops the leading blanks of a continued line ("{app}\s \" + "    ub" = "{app}\s ub"), the guard
   kept them (a false failure);
3. `splitlines()` split at FF / VT / FS / NEL / U+2028 / U+2029, which ISCC treats as ordinary
   characters (a VT before `; Tasks:` hid the condition) -> `split("\n")` after universal newlines;
4. a `//` comment line containing `; Source: ...` was read as an entry (a false failure) -> skipped;
5. `closing-report.md` - written at closing (step 8).

`logical_lines` now strips each physical line's leading spaces / tabs and tests the continuation on
that. New rows tabend, vt (exit 1), slashes (exit 0), lead (`logical_lines` directly): `NEGATIVES: PASS`
(24 rows). Negative control: with the guard of HEAD (`git stash push tools/check_licence_files.py`) the
four new rows FAIL (tabend / vt exit 0, slashes exit 1, lead keeps the blanks) - restored after.
After: `.\build.cmd` -> guard OK, `BUILD SUCCEEDED`; encoding guard `TOTAL: 0 finding(s)`; probe 0 FAIL.

### Review 6 (independent, refute-first; covered the fixes of review 5)

No MUST, no SHOULD. Probe 0 FAIL; `check_negatives.py` 24 rows PASS; `test_release`, `test_dist_summary`,
the encoding guard and `test_bin_help` pass. One NOTE (sev 2), **fixed**: review 5's change tested the
continuation on the line *without* its leading blanks, but ISPP tests the raw line and needs one
character before the blank (measured, 34 cases): two spaces / two tabs / space + tab + backslash
*continue*, one blank + backslash does not. So a continued comment followed by a line of two spaces and
a backslash swallowed the 7-Zip licence entry in ISPP (the reviewer's installer probe copy: L1 FAIL,
L2 FAIL 8 installed) while the guard said OK. Now `CONTINUED = .[ \t]\$` on the raw line; the leading
blanks are still dropped from what is appended. New rows `twosp`, `twotab` (exit 1): `NEGATIVES: PASS`
(26 rows); with the guard of HEAD both FAIL (exit 0). After: `.\build.cmd` -> guard OK, `BUILD
SUCCEEDED`; encoding guard `TOTAL: 0 finding(s)`; probe 0 FAIL.

### Review 7 (independent, refute-first; covered the fix of review 6)

No MUST, no SHOULD. Probe 0 FAIL; on main's script L1 / L2 FAIL; guard OK; 26 rows PASS. `logical_lines`
compared with ISPP's output (`#expr SaveToFile`, `/O-`) on 49 line shapes, LF and CRLF: agreement on every
shape built from spaces and tabs (one blank does not continue, two do; chains; leading blanks; quotes;
CR; NBSP / U+3000). Two NOTEs (sev <= 1), **fixed**:

1. ISPP's blanks are every character #1-#32, not only space and tab (an FF before the final backslash
   continued a comment over the 7-Zip licence entry: the reviewer's probe copy L1 / L2 FAIL, the guard
   OK) -> `CONTINUED = .[\x01- ]\$`, leading blanks `PP_BLANKS` = #1-#32.
2. A Source that climbs out of the Release tree again (`..\build\..\doc\x.txt`) was skipped as a build
   entry -> the build test is now on the normalised path (under `<repo>\build\`).

New rows `ff`, `climb` (exit 1): `NEGATIVES: PASS` (28 rows); with the guard of HEAD both FAIL (exit 0).
After: `.\build.cmd` -> guard OK, `BUILD SUCCEEDED`; encoding guard `TOTAL: 0 finding(s)`; probe 0 FAIL.

### Review 8 (independent, refute-first; covered the fix of review 7)

No MUST, no SHOULD. Probe 0 FAIL; main's script L1 / L2 FAIL. `logical_lines` vs ISPP on 13 more shapes
(#1-#32 blanks, DEL / NBSP not blanks, chains, quotes): 12 agree, the 13th (`\x01\` alone, ISPP keeps
the leading \x01) changes no entry. ISCC also ends a line at a lone CR, as the guard does. The real
script's two build entries (one with `{#MyAppExeName}`) are skipped; `installer_set()` returns exactly
the 9 names. `ff` / `climb` FAIL on the guard of HEAD~1, PASS on HEAD (28 rows). One NOTE (sev 1, **no
change**): installing into a non-dedicated folder that already holds a `LICENSE.txt` or `doc\license\...`
of its own overwrites and later uninstalls them - every installed file behaves so, the default folder
is `{autopf}\Tandem Commander`.
