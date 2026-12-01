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
