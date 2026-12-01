# Research - 441-installer-licence-texts

## R1 Where the installer takes the files from

- **Decision**: from the repository sources (`..\LICENSE`, `..\doc\...`, `..\src\plugins\7zip\7za\DOC\...`,
  relative to the script's folder like the existing `..\build\...` entries), not from the Release tree.
- **Rationale**: the portable packer takes the same sources; the Release tree is the build's output and
  `build.cmd` reconciles it (a file copied there by hand would be a manual step, constitution I).
- **Alternatives**: copy the texts into the Release tree during the build (then both packages and the
  Debug tree get them): a larger change to the build, and the portable packer would then pick them up
  twice; rejected.

## R2 Flags

- **Decision**: `Flags: ignoreversion` on each entry; no `onlyifdoesntexist`, no `uninsneveruninstall`.
- **Rationale**: text files have no version resource; an update must replace an older text with the
  current one. Inno Setup records every installed file in the uninstall log and removes it at uninstall,
  and removes the folders it created (`{app}\doc`, `{app}\doc\license`) when they are empty - FR-005
  needs no `[UninstallDelete]`.
- A missing source file is a compile error in ISCC ("No files found matching ..." / "Source file does
  not exist") - FR-008 holds without extra code. Verified in the implementation (fix-log).

## R3 One list for the portable packer

- **Decision**: move the packer's licence entries into `licence_files()` returning
  `[(relative name, source path), ...]`; `main()` uses it unchanged in effect.
- **Rationale**: the probe compares the installed set with the ZIP's set from the packer itself (SC-002);
  the probe also writes the expected list out independently (L1), so a wrong `licence_files()` cannot
  make both pass.

## R4 How to verify an installation without touching the maintainer's

- **Decision**: the probe compiles a copy with its own `AppId` / `AppName`, without `[Icons]` / `[Run]`,
  with `SourceDir=<repo>\setup`, installs per user into `%TEMP%\tc441_inst\app` and uninstalls.
- **Rationale**: the real `AppId` would find the maintainer's installation (`UsePreviousAppDir` overrides
  `/DIR`) and update it; `[Icons]` would write a Start-menu shortcut named like the real one.
- Measured at 9ea05478: compile 4 s, install and uninstall exit 0, uninstall entry removed,
  `HKCU\Software\Tandem Commander` unchanged.

## R5 PRIVACY.md

- **Decision**: one clause in *Installing and uninstalling*: the installer copies the program files and
  the licence texts (`LICENSE.txt`, the `doc` folder); uninstalling removes them with the program files.
- **Rationale**: the CLAUDE.md standing rule (what the installer writes) and the item's *Expected*.
