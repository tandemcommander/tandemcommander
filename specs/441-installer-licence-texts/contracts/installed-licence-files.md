# Contract - the licence files of an installation (feature 441)

An installation made by `setup/tandemcommander.iss` contains, relative to the installation folder, the
licence file set of [data-model.md](../data-model.md) - the same names and contents as the portable ZIP
(`tools/portable/make_portable_zip.py` `licence_files()`, contract of feature 428
`specs/428-portable-build/contracts/package-layout.md`).

- Installed with every installation and every update (replaced by the current text).
- Removed by the uninstaller with the folders `doc\license` and `doc` when they are empty.
- The installer writes nothing else because of this feature (no registry value, no `[InstallDelete]`).
- Checked by `specs/441-installer-licence-texts/probe/installer_licence_probe.ps1` rows L1, L2, U1.
