# Feature Specification: Commands of external programs no longer use short DOS names

**Feature Branch**: `561-dos-name-variables`
**Created**: 2026-12-28
**Status**: Draft
**Input**: From backlog item short-dos-name-variables-are-removed-from-commands-of. Expected: "**External archivers:** the four variables are gone. A stored command that uses one is converted when the settings are read (also imported ones): the variable is replaced by the one with the full name, in quotation marks, unless it stands in quotation marks already. The rest of the command is unchanged, nothing the user set up is lost, and a settings file is converted only once. **User menu, viewers, editors, Make File List:** the DOS variables are no longer offered in the menus. Commands that are stored with them keep working exactly as before; nothing is converted there. Texts that nothing uses any more are removed in all 11 languages. The places where the program itself takes a short name because of a very long path stay as they are. `CHANGELOG.md` says both in plain words."

## Clarifications

### Maintainer decisions

- The DOS variables of external archivers are removed and stored commands are converted to the long name in quotation marks - practically nobody uses them today (2026-12-27) - binding
- In the user menu, viewers, editors and Make File List the DOS variables are no longer offered, but stored commands with them keep working and are not converted - a command the user wrote must not be broken (2026-12-27) - binding

### Session 2026-12-28 (autonomous run)

- Q: When does a variable "stand in quotation marks already"? → A: when an odd number of quotation marks precedes it in the command, the program name included; then nothing is added (autonomous run: item *Expected*). `\"` does not count for a program that reads it as an ordinary character - every one except 7-Zip, RAR, `cmd.exe` and a program whose command would otherwise end with an open mark (Delphi programs; review 6)
- Q: Where does the opening quotation mark go when a backslash or a quoted text stands directly in front of the variable? → A: where the program still gets the same arguments: in front of the backslashes and of `$(ArchivePath)` (`$(ArchivePath)$(ArchiveDOSFileName)` -> `"$(ArchivePath)$(ArchiveFileName)"`); a quoted text beside it is continued instead of a second one begun (review 1, M1; autonomous run: item *Expected* - "nothing the user set up is lost")
- Q: `$(TargetDOSPath)` in a **packing** command has no folder: its value there is `\` or nothing. Quoted, `"\"` would be read by a program as an open quotation mark. → A: in a packing command it becomes `$(TargetPath)` without quotation marks; the value has no space to protect (autonomous run: item *Expected* - "nothing the user set up is lost")
- Q: How is "converted only once" kept, by a new version number of the settings or by the content? → A: by the content: a command without the variables is never touched, and the converted settings are stored at once. A new version number would also bring back plug-ins the user removed, and it would miss a command written later by an older version (autonomous run: conservative)
- Q: The program refuses a command longer than 128 characters for an archiver whose *Support long names* are switched off, a limit of DOS programs. A converted command has long names and would hit it. → A: this limit goes; the limit of Windows and the check of the user's own programs stay (autonomous run: item *Expected* - "nothing the user set up is lost")
- Q: Does Make File List lose both *DOS Name (8.3)* and *DOS Path*? → A: yes, the decision names Make File List without an exception. The Information Line keeps its *DOS Name (8.3)*: it shows a fact about a file and is not a command (autonomous run: maintainer decision 2)
- Q: What if a converted command would not fit its field? → A: the stored command stays as it is and the trace says so; the text never gets longer than before by the conversion, so this is a guard, not a case (autonomous run: rule of features 097 / 098)
- Q: What does a DOS variable typed into an archiver's command after this change do? → A: it is an unknown variable as any other unknown name: the page takes it, as it takes every text, and the next start converts it; until then the command fails with the message about its variables (autonomous run: item *Expected* - "the four variables are gone")
- Q: Batch Rename and Registry Editor have a menu of variables of their own for the editor they start, with nine DOS variables. Do they belong here? → A: yes, they are settings of an editor: no longer offered, stored commands keep working (autonomous run: maintainer decision 2; finding of severity 2 fixed on the way)
- Q: With *Support long names* switched off, the list of files to pack holds short names. Does that stay? → A: yes, it is what the option means, only relative to the source folder as it was before feature 069; the length of a path is checked as for every other archiver (autonomous run: conservative)

- Q: `cmd.exe` takes the first and the last quotation mark behind `/c` away when there are more than two. → A: such a command is converted as `cmd.exe` reads it and gets a pair of marks around it (`/c "C:\a b\x.cmd" $(ListDOSFullName)` -> `/c ""C:\a b\x.cmd" "$(ListFullName)""`) (review 2, M1; autonomous run: item *Expected*)
- Q: Commands for PowerShell or `bash -c`, where the text is a program of another language? → A: converted by the item's rule and named in the changelog; names with spaces need that language's own marks, which cannot be told from outside (autonomous run: maintainer decision 1)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A stored archiver command works on every disk (Priority: P1)

A user has had an archiver set up for years with a command that hands over short names. After the update it still packs and unpacks, now also on a disk where Windows makes no short names.

**Why this priority**: the present state fails on such a disk, and a wrong conversion would take a working archiver away.

**Independent Test**: settings with such commands are put in place, the program is started, an archive is unpacked and one is packed in folders with spaces, on a disk with and without short names; the stored commands are read back.

**Acceptance Scenarios**:

1. **Given** a stored command with a DOS variable outside quotation marks, **When** the program starts, **Then** the settings hold the same command with the full-name variable in quotation marks, and nothing else in it changed.
2. **Given** the variable stands in quotation marks, **When** the program starts, **Then** only the variable is replaced.
3. **Given** a command without the variables, **When** the program starts, **Then** it is not touched.
4. **Given** settings that were converted, **When** the program starts again, **Then** nothing is converted or stored again.
5. **Given** settings imported from a file (the import from Open Salamander or Altap Salamander does not bring archivers), **When** the program loads them, **Then** their commands are converted likewise.
6. **Given** an archive in a folder without short names, **When** it is unpacked by a command that used a DOS variable, **Then** the files are unpacked.
7. **Given** a packing command with *Support long names* switched off, **When** a file with a long name in an ordinary folder is packed, **Then** the archive is made.

### User Story 2 - The old variables are no longer offered (Priority: P2)

A user who sets up a command sees only variables that work everywhere.

**Independent Test**: the variable menus of the user menu, the viewers, the editors, Make File List, the packers and the unpackers are opened and read.

**Acceptance Scenarios**:

1. **Given** any of these menus or the ones of the editor in Batch Rename and Registry Editor, **When** it is opened, **Then** no entry offers a DOS name or a DOS path and no two separators stand together.
2. **Given** any of the 11 languages, **When** its texts are searched, **Then** the names of the removed entries are not there.

### User Story 3 - A command the user wrote for the user menu keeps working (Priority: P1)

**Independent Test**: user menu, viewer and Make File List commands with DOS variables are stored, run, and their results compared with those before the change.

**Acceptance Scenarios**:

1. **Given** a stored user menu, viewer, editor or Make File List command with DOS variables, **When** it is used, **Then** it gets the same short names as before.
2. **Given** such stored commands, **When** the program starts and ends, **Then** they are unchanged in the settings.

### Edge Cases

- several variables in one command, letter case (`$(archivedosfullname)`), a variable directly after `@` or `=`, a variable with a width (`$(ArchiveDOSFullName:20)`), a doubled dollar (`$$(ArchiveDOSFullName)` is text), a variable without its closing bracket;
- a variable directly behind a backslash, behind `$(ArchivePath)`, beside a quoted text or another DOS variable;
- a quotation mark opened in the program field and closed in the arguments;
- the list file: `$(ListDOSFullName)` becomes `$(ListFullName)`, and the encoding of the list stays;
- the archiver is a plug-in: its entry has no command and nothing happens;
- an older version reads the converted settings: it knows the full-name variables and works;
- settings that cannot be stored (read-only): the commands are converted in memory at every start;
- settings of the version before the archiver clean-up of feature 554: that clean-up runs first and recognises its old commands.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: `ArchiveDOSFileName`, `ArchiveDOSFullName`, `TargetDOSPath` and `ListDOSFullName` MUST NOT be known to the commands of external archivers any more.
- **FR-002**: Every stored command of an external packer or unpacker (packing, moving, unpacking; program and arguments) with one of them MUST be converted when settings are read, from whatever source, to `ArchiveFileName`, `ArchiveFullName`, `TargetPath`, `ListFullName`, in quotation marks unless it stands in them already.
- **FR-003**: The rest of a command MUST stay the same byte for byte, except quotation marks (and the backslashes doubled for them) that are moved or added so that the program gets the same arguments; an entry, its name, order and options MUST NOT change.
- **FR-004**: Converted settings MUST be stored so that the next start finds nothing to convert; settings without the variables MUST NOT be written because of this change.
- **FR-005**: A command that cannot be converted MUST stay as stored and be reported in the trace; it MUST NOT be cut.
- **FR-006**: A converted command MUST work with *Support long names* off with ordinary long names and folders, and the names in the list file MUST be relative to the source folder.
- **FR-007**: The variable menus of the user menu, the viewers, the editors (also those of Batch Rename and Registry Editor) and Make File List MUST NOT offer DOS variables.
- **FR-008**: Stored commands of FR-007's places MUST keep their results and MUST NOT be converted.
- **FR-009**: Texts nothing uses any more MUST be removed in all 11 languages.
- **FR-010**: The program's own use of a short name for a very long path MUST stay.
- **FR-011**: `CHANGELOG.md` MUST say both changes in plain words.

### Key Entities

- **Archiver command**: a program field and an arguments field; a packer has them for packing and for moving, an unpacker for unpacking.

## Success Criteria *(mandatory)*

- **SC-001**: On a disk without short names, unpacking by a command that used a DOS variable succeeds (before: refused by the archiver).
- **SC-002**: All stored test commands read back exactly as expected after one start; the second start changes nothing.
- **SC-003**: The menus of all places hold 0 DOS entries (before: 8, 8, 8, 8 and 2).
- **SC-004**: Stored user menu, viewer and Make File List commands give the same results as before the change.
- **SC-005**: 0 texts without a use are left in the 11 languages by this change.

## Assumptions

- The names of the full-name variables exist in every released version, so settings shared with an older version work there; 0.7.0 itself still has the limit of 128 characters for an archiver with *Support long names* off.
- The product ships no manual; the sources of the old one are corrected where they list the removed variables.
