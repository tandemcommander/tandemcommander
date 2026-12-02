# Research: 447 installer-silent-simple

Sources: the Inno Setup 7 help shipped with the compiler (`C:\Program Files\Inno Setup 7\ISetup.chm`,
decompiled), the Inno Setup source `Projects/Src/Setup.MainFunc.pas` (jrsoftware/issrc `main`,
downloaded 2026-12-02), the tree at `e51a781e`, and the probe of this feature (`probe/`).

## R1 - Removing the licence page

- **Decision**: delete `LicenseFile=license.txt` from `[Setup]` and delete `setup/license.txt`.
- **Rationale**: Inno Setup shows the *License Agreement* page only when `LicenseFile` (or a
  language's `LicenseFile`) is set; none of the eight `[Languages]` entries sets one.
  `setup/license.txt` is byte-identical to the repository's `LICENSE` (`cmp`), which the installer
  already installs as `LICENSE.txt` (feature 441); no file, script or check outside `specs/` and
  agent traces refers to `setup/license.txt`.
- **Alternatives**: keep the file "for reference" - rejected, a second copy of the GPL text that
  nothing uses only invites drift. `InfoBeforeFile` (show without accepting) - rejected, the
  maintainer asked for no display at all.

## R2 - Removing the AI disclaimer page

- **Decision**: delete the whole `[CustomMessages]` section (it holds only the disclaimer's 32
  strings) and the disclaimer code of `[Code]` (variables, `DisclaimerCheckClick`,
  `InitializeWizard`, the disclaimer branch of `CurPageChanged`). Keep features 080 / 087
  (`RemoveStaleCrashReporter`, `RemoveStale7zWrapper`, `CurStepChanged`).
- **Rationale**: the page is the only custom page; nothing else uses those messages. The lesson of
  072 (a page that disables *Next* aborts every silent install) is kept as a one-line warning
  comment next to `CurPageChanged`.
- **Alternatives**: keep the disclosure as an unchecked info page - rejected by the maintainer
  (spec Clarifications, Q2 of `/speckit-specify`). The disclosure stays in `README.md`.

## R3 - Removing the *Ready to Install* page and the *Install* caption

- **Decision**: `DisableReadyPage=yes`; in `CurPageChanged` set only `wpSelectTasks`'s caption to
  `SetupMessage(msgButtonInstall)`. (First implemented as the Inno help's example - Install on
  `wpSelectTasks` / `wpReady`, Finish on `wpFinished`, Next elsewhere; review 1 F1 showed from
  `Setup.WizardForm.pas` `SetCurPage` that Inno already sets every page's caption before it calls
  `CurPageChanged`, *Finish* also on a `wpPreparing` page that needs a restart, which the example's
  `else` branch would turn into *Next*.)
- **Rationale**: help topic *DisableReadyPage*: "Setting this to yes does not automatically change
  the caption of the Next button on the new last pre-installation wizard page to Install. You must
  do so manually instead." With `DisableProgramGroupPage=yes` (already set) and one task
  (`desktopicon`), the last pre-installation page is *Select Additional Tasks* on a fresh install
  and on an update alike (on an update `DisableDirPage=auto` skips the folder page, the tasks page
  stays). The help also says the directive is ignored in a non-silent run when no wizard page was
  shown before the Ready page - then `wpReady` is shown, and Inno's `SetCurPage` captions it *Install* itself.
  `SetupMessage` returns the active language's text, so all eight languages get their own
  *Install* (`ButtonInstall` of each `.isl`; English `&Install`, Czech `&Instalovat`).
- **Alternatives**: hard-code the caption per language in `[CustomMessages]` - rejected, the
  `.isl` already has it. Disable the tasks page as well - rejected (maintainer chose option B, the
  desktop-icon choice stays).

## R4 - The default install mode and the command-line switches (verified in the source)

`HandlePrivilegesRequiredOverrides` in `Setup.MainFunc.pas` (`main`, around line 3063):

1. `if HasInitPrivilegesRequired and (proCommandLine in ...PrivilegesRequiredOverridesAllowed)` -
   an explicit `/ALLUSERS` / `/CURRENTUSER` is applied **first**; the previous installation is not
   even looked up. => clarification Q (opposite switch) holds: the switch wins and makes a
   separate installation.
2. else, with `dialog` allowed and `UsePreviousPrivileges=yes` (default), it checks
   `HKEY_LOCAL_MACHINE` and `HKEY_CURRENT_USER` for `<AppId>_is1`:
   - only HKLM -> administrative mode; only HKCU -> non administrative mode (`prLowest`, so
     `NeedToRespawnSelfElevated` is not asked to elevate: **no UAC**);
   - **both or neither** -> `if not InitSuppressMsgBoxes` the install-mode **dialog is shown -
     also in a `/SILENT` or `/VERYSILENT` run**; with `/SUPPRESSMSGBOXES` (which counts only
     together with `/SILENT` / `/VERYSILENT`, line ~3275) the compiled default stays
     (`PrivilegesRequired=admin` -> per machine, elevation requested).
- **Decision**: keep `PrivilegesRequired` at its default (admin) and
  `PrivilegesRequiredOverridesAllowed=dialog` (maintainer, Q1 = A). Document the unattended forms
  **with `/SUPPRESSMSGBOXES`** as mandatory: `/VERYSILENT` alone on a machine without the program
  stops at the install-mode question. The probe's negative control measures this.
- **Consequences recorded for the documentation**: a machine with both installations updates the
  per-machine one in an unattended run without a switch (suppressed dialog -> compiled default).
- **Alternatives**: `PrivilegesRequired=lowest` (B) and a self-relaunch when elevated (C) -
  rejected by the maintainer; C would also lose the exit code (a `False` from `InitializeSetup` is
  exit code 1 for winget and the in-app update).

## R5 - Exit codes

Help topic *Setup Exit Codes*: 0 success (also `/HELP`), 1 failed to initialize (also a cancelled
install-mode question - `Abort` during initialisation, measured: probe S0 exit 1), 2 cancelled
before installing (also a refused UAC prompt, `RespawnSetupElevated`), 3 fatal between phases,
4 fatal during installation, 5 cancelled or *Abort* during installation (what
`/SUPPRESSMSGBOXES` answers to a file-in-use box), 7 / 8 *Preparing to Install* refused (8 = needs
a restart). "Any non-zero exit code indicates that Setup was not run to completion." The contract
quotes this.

## R6 - Consumers that must not change

- In-app update (420-422, `src/common/salupdinstall.h` `SalUpdBuildInstallerArgs`): always
  `/SP- /SILENT /SUPPRESSMSGBOXES /NORESTART /CLOSEAPPLICATIONS /RESTARTAPPLICATIONS` plus
  `/ALLUSERS` or `/CURRENTUSER` from the program's own uninstall entry - rule 1 of R4, unaffected;
  the removed pages were never shown in a silent run anyway (072 guard). No source change.
- winget (`tools/winget/templates/installer.yaml.in`): one `Scope: machine` entry, no switch;
  winget runs Inno packages with `/SP- /VERYSILENT /SUPPRESSMSGBOXES /NORESTART` and elevated, so
  with neither installation present the suppressed dialog keeps the admin default - unchanged.
  Only the README's text about the disclaimer page changes.
- `PRIVACY.md` *Installing and uninstalling*: what the installer copies, writes and removes does
  not change (pages are UI only; `setup/license.txt` was never installed). Checked, no edit.
- `tools/check_licence_files.py`: reads `[Files]`, which this feature does not touch.
- `tools/release/release.py` / `/tandem-release`: read only `MyAppVersion` from the script.

## R7 - How to measure without touching the maintainer's installation

- The machine has Tandem Commander 0.4.0 installed per machine (`HKLM ... {35C0B0DC-...}_is1`,
  `C:\Program Files\Tandem Commander\`), and this session is not elevated (medium integrity, UAC
  on, consent prompt for administrators). Anything that needs elevation would raise a UAC prompt
  on the maintainer's secure desktop: **not driven**, recorded as a person's step.
- **Decision**: a probe installer generated from `setup/tandemcommander.iss` with only the identity
  (`AppId`, `MyAppName`) and the payload (`[Files]`, `[Icons]`, `[Run]`) replaced; `[Setup]`,
  `[Languages]` and `[Code]` are copied verbatim, so the wizard pages, captions and mode logic are
  the real script's. It installs per user only, on the hidden desktop
  (`tools/run_on_hidden_desktop.ps1`), and uninstalls itself.
- The real script is compiled with `ISCC /O<scratch>` (never into `setup/output`, where an
  unsigned `tandemcommander-0.4.0-x64-setup.exe` could be mistaken for the release asset), and
  that real installer is run once per user into a scratch folder to check the installed licence
  texts end to end, then uninstalled (precedent: feature 420's `e2e_peruser.ps1`).
