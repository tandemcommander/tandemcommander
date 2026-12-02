# Implementation Plan: A straightforward installer without the licence and AI-disclaimer pages, with a simple unattended install

**Branch**: `447-installer-silent-simple` | **Date**: 2026-12-02 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/447-installer-silent-simple/spec.md`

## Summary

Remove three wizard pages from the Inno Setup installer - the GPL *License Agreement*, the custom
AI *Disclaimer* page with its mandatory checkbox, and *Ready to Install* - so an interactive
installation needs no acceptance and one page fewer; label the last pre-installation page
*Install*. Keep the install-mode logic exactly as it is (per-machine default, `dialog` override,
previous-installation lookup) and document the unattended command lines, with the facts measured in
Inno Setup's source: `/SUPPRESSMSGBOXES` is required for a truly unattended run, a mode switch wins
over an existing installation, an update needs no switch. No product binary, plug-in, string table
or winget manifest changes.

## Technical Context

**Language/Version**: Inno Setup script (Pascal Script `[Code]`), compiled by Inno Setup 7 (6 accepted by `build_setup.cmd`)
**Primary Dependencies**: Inno Setup compiler `ISCC.exe`; the Release output tree for the real installer
**Storage**: N/A (the installer's own uninstall registry entries are unchanged)
**Testing**: static checks (`tools/check_licence_files.py`, grep), compile of the real script, a GUI/silent probe on the hidden desktop with a probe installer generated from the real script (research R7)
**Target Platform**: Windows 10 19041+ / 11 x64 (installer `ArchitecturesAllowed=x64compatible`)
**Project Type**: desktop application installer
**Performance Goals**: N/A
**Constraints**: no change of `AppId`, `PrivilegesRequiredOverridesAllowed=dialog`, `[Files]`, `[InstallDelete]` (none), Restart Manager behaviour; nothing elevated during automated validation (UAC on the maintainer's desktop)
**Scale/Scope**: one script (`setup/tandemcommander.iss`), one deleted file (`setup/license.txt`), docs (`README.md`, `tools/winget/README.md`, `CHANGELOG.md`), the feature's records

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

| Principle | Assessment |
|---|---|
| I. Build Reproducibility | The script still compiles with Inno Setup 6 and 7 (only long-standing directives and `SetupMessage` / `msgButton*` are used); `build_setup.cmd` and `build.cmd` unchanged; one fewer source file. PASS |
| II. Backward Compatibility | User-visible installer change is deliberate and documented (CHANGELOG *Unreleased*, README). Existing installations update in their own mode; the in-app update and winget keep their command lines; no stored data, registry root or identity changes. PASS |
| III. Incremental Modernization | Small, isolated change of one script. PASS |
| IV. Windows Platform Commitment | Native installer kept. PASS |
| V. Plugin Architecture Preservation | No plug-in or ABI change. PASS |
| VI. UI Consistency | Standard Inno Setup pages only; the *Install* caption comes from each language's `.isl`, so all eight languages stay consistent. PASS |
| Release documentation / `PRIVACY.md` | What the installer writes or removes does not change (pages are UI only) - checked, no edit (research R6). PASS |
| CLAUDE.md installer rules | `PrivilegesRequiredOverridesAllowed=dialog` kept; no `[InstallDelete]`; `AppId` untouched. PASS |

Post-design re-check: unchanged - PASS.

## Project Structure

### Documentation (this feature)

```text
specs/447-installer-silent-simple/
├── spec.md
├── plan.md                 # this file
├── research.md             # R1-R7
├── data-model.md           # install-mode decision table, wizard page sequence
├── quickstart.md
├── contracts/
│   └── installer-command-line.md
├── checklists/requirements.md
├── probe/                  # installer_probe.ps1, result.txt
├── fix-log.md
├── closing-report.md
└── tasks.md
```

### Source Code (repository root)

```text
setup/
├── tandemcommander.iss     # [Setup] LicenseFile removed, DisableReadyPage=yes;
│                           # [CustomMessages] removed; [Code] disclaimer removed,
│                           # CurPageChanged sets Install/Finish/Next captions
└── license.txt             # deleted
README.md                   # Installing: unattended installation
tools/winget/README.md      # no disclaimer page any more; /SUPPRESSMSGBOXES note
CHANGELOG.md                # ## [Unreleased] entry
specs/FEATURE-HISTORY.md    # 447 entry
```

**Structure Decision**: installer script and documentation only; validation through a probe
installer generated from the real script (research R7).

## Complexity Tracking

No violations.
