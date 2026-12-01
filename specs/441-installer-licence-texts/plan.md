# Implementation Plan: The installer installs the licence texts the notices promise

**Branch**: `441-installer-licence-texts` | **Date**: 2026-12-01 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/441-installer-licence-texts/spec.md`

## Summary

The installer (`setup/tandemcommander.iss`) packs only the Release output tree, which holds no
licence text, so an installation carries 7-Zip (LGPL 2.1) without the LGPL text that
`doc/third_party.txt` says is included, and no GPL text either. The fix adds five `[Files]` entries
that install the portable ZIP's licence set from the repository sources - `LICENSE` as
`LICENSE.txt`, `doc\third_party.txt`, `doc\license\*.txt`, and the two 7-Zip texts renamed as
`doc\license\license_lgpl21.txt` / `doc\license\7zip_license.txt`. Inno Setup's uninstall log
removes them (and the folders it created, once empty) at uninstall. The portable packer's list
becomes one function, `licence_files()`, so the probe can compare the two sets. `PRIVACY.md`
*Installing and uninstalling* names the licence texts. Maintainer decisions followed: none on the
item.

## Technical Context

**Language/Version**: Inno Setup 7 script (`.iss`); Python 3 (packer); PowerShell 5.1 (probe)
**Primary Dependencies**: Inno Setup compiler `ISCC.exe` (build machine: `C:\Program Files\Inno Setup 7`)
**Storage**: files in the installation folder; the installer's uninstall log
**Testing**: `probe/installer_licence_probe.ps1` (compile a probe copy, silent per-user install into
`%TEMP%`, checks, silent uninstall); `tools/portable/test_dist_summary.py` unaffected; `zip_check.py`
of feature 428 for the ZIP
**Target Platform**: Windows 11 x64
**Project Type**: desktop application packaging
**Performance Goals**: n/a (9 small text files, ~120 KB)
**Constraints**: CLAUDE.md installer rules - keep `PrivilegesRequiredOverridesAllowed=dialog`, never
`[InstallDelete]`, `AppId` unchanged; `PRIVACY.md` in the same change
**Scale/Scope**: one script section, one Python function, one PRIVACY paragraph

## Constitution Check

- I. Build Reproducibility: the installer compile stays one command (`build.cmd full release setup`
  / `setup\build_setup.cmd`); the sources are repository files with relative paths - PASS.
- II. Backward Compatibility: an update over 0.1.0+ only adds files; nothing removed or moved; the
  Restart Manager list grows by text files no process holds - PASS.
- III. Incremental: a small additive change - PASS.
- IV. Windows: n/a - PASS.
- V. Plugin Architecture: no plug-in or ABI change - PASS.
- VI. UI Consistency: no UI change (the wizard pages are unchanged) - PASS.
- Technical constraint *License GPLv2 or later; dependencies GPLv2-compatible*: this feature makes the
  distribution meet the LGPL's notice obligation - PASS.

Post-design re-check: unchanged, PASS.

## Project Structure

### Documentation (this feature)

```text
specs/441-installer-licence-texts/
├── plan.md
├── research.md
├── data-model.md
├── quickstart.md
├── contracts/installed-licence-files.md
├── fix-log.md
├── probe/installer_licence_probe.ps1 (+ result_*.txt)
└── tasks.md
```

### Source Code (repository root)

```text
setup/tandemcommander.iss              # [Files]: five licence entries
tools/portable/make_portable_zip.py    # licence_files(): the licence set, used by main() and the probe
PRIVACY.md                             # Installing and uninstalling: the licence texts
CHANGELOG.md                           # [Unreleased] entry
```

**Structure Decision**: no new source folder; the change lives in the installer script and the
packer that already define the two packages.

## Complexity Tracking

No violations.
