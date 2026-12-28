---
title: Short DOS name variables are removed from commands of external programs
type: improvement
status: in-progress
severity: 3
area: archives
source: manual
who: agent
created: 2026-12-27
updated: 2026-12-28
verified: 2026-12-28 8627b8770
effort: M
feature: 561
related: []
depends-on: []
reason: -
---

# Short DOS name variables are removed from commands of external programs

## Problem

Commands of the program can contain variables that give a file or folder under its short DOS name (8.3): four for external archivers and eight for the user menu, viewers and editors. Nothing the program sets up today needs them, and programs for DOS do not run on 64-bit Windows.

They are also unreliable. Windows makes short names only on volumes where this is switched on. Elsewhere such a variable gives the long name, and because the commands are written without quotation marks, a name with a space falls apart into several words and the started program fails.

## Evidence

Read at 1f19a3b04 (`main`):

- **External archivers:** `ArchiveDOSFileName`, `ArchiveDOSFullName`, `TargetDOSPath`, `ListDOSFullName` (`src/pack3.cpp:142-145`, expanded by `PackExpArcDosName` and its neighbours). Feature 084 stopped offering them in the settings (`ArgsCustomPackers`, `src/pack3.cpp:197`); commands stored earlier or typed by hand still expand them. No default archiver uses them; the only commands with them in the code are the conversion of very old LHA settings (`src/packers.cpp:294-360`).
- **User menu, viewers, editors:** `DOSPath`, `DOSName`, `DOSFullName`, `DOSFullPath`, `DOSWinDir`, `DOSSysDir`, `DOSNamePart`, `DOSExtPart` (`src/execute.cpp:75-90`) are offered in `UserMenuArgsExecutes` and `ArgumentsExecutes`; `DOSPath` also in `MakeFileListItems`.
- **Measured 2026-12-27** (run of feature 558, probe `specs/554-mark-of-the-web/probe/motw554_probe.ps1`): with the test folder on a volume without short names, 9 rows `X-dosfull-*` and `X-dosfile-*` failed (an archive `a long name 555.cwd`, `tar.exe` ended with exit code 1); with the test folder on drive C, which has short names, the same rows passed before.

## Expected

- **External archivers:** the four variables are gone. A stored command that uses one is converted when the settings are read (also imported ones): the variable is replaced by the one with the full name, in quotation marks, unless it stands in quotation marks already. The rest of the command is unchanged, nothing the user set up is lost, and a settings file is converted only once.
- **User menu, viewers, editors, Make File List:** the DOS variables are no longer offered in the menus. Commands that are stored with them keep working exactly as before; nothing is converted there.
- Texts that nothing uses any more are removed in all 11 languages.
- The places where the program itself takes a short name because of a very long path stay as they are.
- `CHANGELOG.md` says both in plain words.

## Decisions

- The DOS variables of external archivers are removed and stored commands are converted to the long name in quotation marks - practically nobody uses them today (2026-12-27)
- In the user menu, viewers, editors and Make File List the DOS variables are no longer offered, but stored commands with them keep working and are not converted - a command the user wrote must not be broken (2026-12-27)

## Approach

- The conversion of one command line is a pure function in a header under `src/common/` with `saltests` checks: no variable, one, several, inside quotation marks, after `@`, after `=`, letter case as the expansion takes it, a result that is too long (the command then stays as it is and is reported, never cut).
- `ListDOSFullName` becomes `ListFullName`; check which encoding the list file then has for such a command.
- Look at older versions that read the same settings afterwards: the converted command must work there too.
- Rows `X-dos*` of the 554 probe become rows of the conversion.

## Log

- 2026-12-27 — created (source manual)
- 2026-12-27 — edited Approach
- 2026-12-27 — added to Decisions
- 2026-12-27 — moved to Next position 5
- 2026-12-28 — verified at 8627b8770: probe dos561_probe.ps1 on the build of 8627b8770: the variables expand, 8 of them offered in 4 menus and 2 in Make File List, unpacking from a folder without short names fails (tar exit code 1)
- 2026-12-28 — run started, feature 561
