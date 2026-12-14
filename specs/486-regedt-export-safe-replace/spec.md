# Feature Specification: Registry Editor Export never loses the file it replaces

**Feature Branch**: `486-regedt-export-safe-replace`
**Created**: 2026-12-14
**Status**: Draft
**Input**: User description: "Backlog item registry-editor-export-deletes-the-old-file-before-the-new - implement exactly what it describes." From backlog item registry-editor-export-deletes-the-old-file-before-the-new.

## Clarifications

### Session 2026-12-14

- Q: How is the export kept away from the old file while it runs? → A: The plug-in creates a new, uniquely named temporary file in the target's own folder (`tcr`, four hexadecimal digits, `.tmp`) and has the export tool write into that file; only then does the file take the target's place through the project's safe replace (feature 105). The old file is never deleted or opened for writing before that (autonomous run: item - "exports into a temporary file in the target folder ... safe replace, feature 105").
- Q: `reg.exe EXPORT` asks "overwrite?" on its hidden console when its output file exists (measured: the program hangs). How is that prompt avoided? → A: The temporary file is reserved first (created new, so no other file is ever touched) and `reg.exe` is told `/y` - it may overwrite only that reserved file of the plug-in's own (autonomous run: item - "export to a fresh unique name in the target folder, or `/y`").
- Q: What counts as a successful export? → A: The tool ended with exit code 0 and the temporary file is not empty. `regedit.exe` reports 0 also when it wrote nothing (measured: a missing key), so the size decides there; anything else is a failure, the temporary file is deleted and the old file stays as it was (autonomous run: item - "only a successful, non-empty export replaces the target").
- Q: What does the user see on failure? → A: The existing message "There was an error while exporting registry data." - with the system's reason when there is one (the temporary file could not be created, the tool could not be started) and without the unrelated system text it carried before (it appended whatever the last error was). When the replace step itself fails, the existing "Cannot replace existing file." with the system's reason; the old file stays (autonomous run: item - "a failed export leaves the old file as it was and says so"; conservative - existing texts).
- Q: The replace finds the target gone (deleted by someone else meanwhile) and the new export cannot be moved into its place either - what then? → A: The new export is kept under its temporary name and a new message names that file; it is never deleted (autonomous run: rule - `CLAUDE.md` *Never lose the user's data*, the `srrLeftAtTemp` contract of `salsafereplace.h`). This is the one new UI string.
- Q: The export of the whole registry (`reg:\`) starts `regedit.exe /e`, which for an administrator with UAC fails to start (740, measured) - before this feature after the old file was deleted. Does the feature make that export work? → A: Yes, as a finding fixed on the way (severity 5: a function that does not work, a workaround exists): `regedit.exe` is started with `__COMPAT_LAYER=RunAsInvoker` in its own environment, so it runs with the user's token without asking for elevation (measured: the whole registry exported, exit 0). What the user's token cannot read is left out, as for an unelevated `regedit` (autonomous run: stop-rules rule 11, severity 5 or less fixed in the feature; conservative - no elevation prompt is added).
- Q: The key name goes onto the tool's command line in quotes without escaping; a key name holding `"` failed (measured) or changed the tool's arguments. Escape or refuse? → A: Escape by the rules `CommandLineToArgvW` and the C runtime use (backslashes before a quote doubled, the quote as `\"`, trailing backslashes doubled); measured: `Quote"Key` and `Inj" /y "` export correctly (autonomous run: item - "Escape by the CommandLineToArgvW rules, or refuse such names"; the first option keeps such keys exportable).
- Q: The system or Windows folder cannot be read (`GetSystemDirectoryW` / `GetWindowsDirectoryW` fail)? → A: The export is refused with "Unable to start reg.exe / regedit.exe." and the system reason; a bare program name is never searched for (autonomous run: item - *Minor* line; conservative - refuse).
- Q: A command line that does not fit? → A: It is built on the heap at its real length; one longer than Windows accepts (32,767 characters) is refused like a failed start - never cut (autonomous run: rule - `CLAUDE.md` "A path or name is never cut").
- Q: The target is a file symbolic link? → A: The file the link leads to is replaced and the temporary file is made in that file's folder; the link stays a link (feature 399's `SalReplaceTargetOfLinkW`). A link that cannot be resolved keeps its own name and the replace then fails safe with the message - nothing is lost (autonomous run: rule - safe replace, feature 399 precedent; before, the link was deleted and replaced by a plain file).
- Q: Does the wait for the tool change (it is `INFINITE` on the main thread)? → A: No. With the reserved file and `/y` no tool prompt can be reached; `regedit.exe` shows its own error boxes visibly. A cancellable wait is not part of the item (autonomous run: conservative).
- Q: `PRIVACY.md` lists every temporary file the program writes next to a user's file. → A: Its *Temporary files* section gets one paragraph for the Registry Editor's export file (`tcr`, four characters, `.tmp`), in the same change (autonomous run: rule - `CLAUDE.md` *Public claims*: "Update it in the same change as ... a change to what is stored, where"; it describes reachable code, as features 432 / 454 / 460 did).
- Q: After a failed export, does the Export dialog open again or does the command end? → A: The command ends after the message, as a failed export ended before; the existing "show the dialog again" cases (bad path, key cannot be opened, target is a folder, *No* to the question) stay as they are (autonomous run: conservative - keeps today's flow).
- Q: Does a read-only target that the user agreed to replace stay read-only after the export? → A: No - as before (the old file was deleted and a new one written), the replaced file is not read-only; its other attributes, its ACL and its creation time are kept by the safe replace (autonomous run: conservative - today's visible result for the case the item names).

### Maintainer decisions

None (the item has no `## Decisions`).

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A failed export keeps the old file (Priority: P1)

A user exports a registry key into a `.reg` file that already exists and confirms the replace question. The export then fails - the key was deleted meanwhile, the folder does not allow creating files, a key name the tool could not read before, the tool cannot start.

**Why this priority**: The defect of the item: today the old file is deleted first and the user ends with no file at all.

**Independent Test**: The hidden-desktop probe answers *Yes* and makes the export fail (deletes the key while the question is shown; a folder that denies creating files); the old file must still hold its content and a message must say the export failed.

**Acceptance Scenarios**:

1. **Given** an existing `.reg` file and a key that is deleted while the replace question is shown, **When** the user answers *Yes*, **Then** the file holds exactly its old content, an error message is shown, and no temporary file is left in the folder.
2. **Given** an existing `.reg` file in a folder that allows deleting but not creating files, **When** the user answers *Yes*, **Then** the file holds its old content and an error message is shown.

---

### User Story 2 - A successful export still replaces or creates the file (Priority: P1)

The user exports into a new file, over an existing file, or over a read-only file they agreed to replace.

**Why this priority**: The normal path must keep working exactly as before.

**Independent Test**: Probe rows NEW, REPLACE, READONLY, ANSWER-NO.

**Acceptance Scenarios**:

1. **Given** no file of that name, **When** the user exports, **Then** the file is created with the key's export and no message is shown.
2. **Given** an existing file, **When** the user answers *Yes*, **Then** the file holds the new export and no temporary file remains.
3. **Given** an existing read-only file, **When** the user answers *Yes*, **Then** it holds the new export.
4. **Given** an existing file, **When** the user answers *No*, **Then** the Export dialog opens again and the file is unchanged.

---

### User Story 3 - Keys with unusual names and the whole registry export (Priority: P2)

The user exports a key whose name holds a quote, or the whole registry (`reg:\`).

**Why this priority**: Both were measured as certain loss paths over an existing file; making them work is the finding fixed on the way.

**Independent Test**: Probe rows QUOTE and WHOLE.

**Acceptance Scenarios**:

1. **Given** a key named `Quote"Key`, **When** it is exported over an existing file, **Then** the file holds that key's export.
2. **Given** an administrator account with UAC (the program not elevated), **When** the whole registry is exported over an existing file, **Then** the file holds the export (what the user can read) and no message is shown.

### Edge Cases

- The target's folder does not exist or denies creating files: the temporary file cannot be created - the error with the system reason; nothing touched.
- The tool runs but writes nothing (`regedit.exe` exit 0 without output): the empty temporary file is deleted; failure reported; the old file stays.
- The replace fails (the target in use without delete sharing, access denied): the temporary file is deleted; "Cannot replace existing file." with the reason; the old file stays.
- The target vanishes before the replace and the new file cannot take its name: the new export is kept under its temporary name, which the message names.
- A target that is a directory: refused as before ("Target file name is already used for a directory.").
- A target that is a file symbolic link: the file it leads to is replaced; the link remains.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The Export MUST NOT delete, truncate or open for writing an existing target file before a new export is complete.
- **FR-002**: The export MUST be written into a new temporary file in the target's folder whose name did not exist before (created as new), and only that file may be overwritten by the export tool.
- **FR-003**: Only an export whose tool ended with exit code 0 and whose output is not empty MAY replace or create the target; the replace MUST go through the project's safe replace (feature 105), which keeps the target on every failure.
- **FR-004**: On every failure the temporary file MUST be deleted, except when it holds the only copy of the new export (the target vanished and the move failed) - then it MUST be kept and named to the user.
- **FR-005**: Every failure MUST be reported with a message; a system reason is shown only when it belongs to the failure. After a failed export the command ends (the dialog is not shown again).
- **FR-006**: The export tool MUST NOT be able to stop at an interactive question (no hang).
- **FR-007**: The key name MUST reach the tool as exactly one argument whatever characters it holds (quotes, slashes, spaces).
- **FR-008**: The tool MUST be started from the system / Windows folder; when that folder cannot be read, the export MUST be refused.
- **FR-009**: The whole-registry export MUST start without asking for elevation and run with the user's rights.
- **FR-010**: A command line longer than Windows accepts MUST be refused, never cut.
- **FR-011**: The Export's return value MUST say whether the export succeeded.
- **FR-012**: The command-line rules (argument quoting, environment entry, success decision) MUST be pure functions in a header under `src/common/` with `saltests` checks.

### Key Entities

- **Target file**: the `.reg` file the user named; existing (confirmed replace) or new.
- **Temporary export file**: `tcr` + four hexadecimal digits + `.tmp` in the target's folder; lives from just before the export until the replace or the failure.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: In every failing-export probe row (key gone, folder denying creation) the target file holds its old content byte for byte, and a message is shown - 0 of these rows lose the file (before: 4 of 4 failing rows lost it).
- **SC-002**: Every successful-export row (new, replace, read-only, quote key, whole registry) leaves the target holding the new export and 0 temporary files in the folder.
- **SC-003**: No row hangs: every probe row completes within its time limit.
- **SC-004**: The pure rules have `saltests` checks that fail when the quoting or the success rule is broken.

## Assumptions

- Assumption (autonomous run): `reg.exe` writes its output only after it has read the key (measured: a missing key leaves the target untouched), and both tools overwrite an existing output file with `/y` / silently (measured).
- Assumption (autonomous run): the export tools stay `%SystemRoot%\System32\reg.exe` and `%SystemRoot%\regedit.exe` (unchanged).
- Assumption (autonomous run): only the Registry Editor plug-in changes; no plug-in interface, registry layout or installer change.
