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
