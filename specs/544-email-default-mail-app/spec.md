# Feature Specification: Files > Email opens the message in the default mail app, and never writes behind its memory

**Feature Branch**: `544-email-default-mail-app`
**Created**: 2026-12-23
**Status**: Draft
**Input**: User description: "Backlog item email-files-subject-heap-overrun (backlog/items/email-files-subject-heap-overrun/desc.md) - implement exactly what it describes." From backlog item email-files-subject-heap-overrun.

## Background (measured at c72f1da87, Windows 11 build 26300)

- **Heap overrun**: the subject of the message lists the file names. The separator between two names is copied with the length
  of the name before it. Copied verbatim into a harness, AddressSanitizer reports `READ of size 200` behind the text `", "`;
  the same copy writes 200 bytes where about 10 are left.
- **The wrong mail program**: the command talks to the program registered for the old Windows mail interface (*Simple MAPI*),
  not to the default mail app of Windows Settings. On the machine of the report the first is classic Outlook without a
  profile, the second the new Outlook, which does not offer that interface. The user gets a dialog of classic Outlook about a
  missing profile, nothing is sent, and Tandem Commander says nothing.
- **Accented names**: names are handed over as UTF-8 through a function that expects the Windows code page. What arrives is
  measured in this feature.

## Clarifications

### Maintainer decisions

- The error "create a Microsoft Outlook profile" is solved in this item, together with the heap overrun - the maintainer gets it on every use of the command (2026-12-23) - binding
- The command uses the default mail app set in Windows, not classic Outlook as such - classic Outlook is on its way out (2026-12-23) - binding
- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants the item finished whole (2026-12-23) - binding
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, each different and recorded in `fix-log.md`, and ten review rounds with MUST findings (a stop for no progress only when three reviews in a row repeat the same MUST finding unchanged) - more rounds of testing are allowed so that the item closes successfully (2026-12-23) - not followed (procedure): it decides how the run works, not what is built (SKILL.md step 3.0); the maintainer's instructions for this batch set the same limits, so the run keeps them

### Session 2026-12-23

- Q: How does a default app that is no Simple MAPI client get the files: an unsent message file, or the Windows Share dialog? → A: the message file; it opens the new message at once, the Share dialog asks for the app again (autonomous run: item, "opens a new message with the files attached in the default mail app")
- Q: The default app is a registered Simple MAPI client, but another program is the selected one? → A: it gets the files through its own registered interface; when it has none that can be used, through a message file (autonomous run: item, "Simple MAPI stays the way for a default app that is itself the registered MAPI client")
- Q: A default app that opens addresses but no message files (a web browser)? → A: a message names the app and says what to do; no other mail program is tried (autonomous run: item, "the program says so itself")
- Q: How large may the files of a message file be? → A: 150 MB together, the largest message common mail services accept; more is refused with a message (autonomous run: conservative, no gigabytes written to the disk)
- Q: How long is a message file kept? → A: one hour; mail apps read it when they open it, and a shorter time could take it away from an app that is still starting (autonomous run: conservative)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - The message opens in the mail app I use (Priority: P1)

The user selects files and chooses **Files > Email**. A new message opens in the app set as the default for e-mail in Windows
Settings, with the files attached, whichever app it is.

**Why this priority**: on a machine with the new Outlook the command never works today.

**Independent Test**: a stand-in mail app that is the default one and is not a Simple MAPI client, beside another registered
Simple MAPI client: the stand-in gets the files, the other client is not called.

**Acceptance Scenarios**:

1. **Given** the default mail app opens message files and is not the Simple MAPI client, **When** the user e-mails two files,
   **Then** that app opens a new, unsent message with both files attached, and the registered Simple MAPI client is not started.
2. **Given** the default mail app is itself the registered Simple MAPI client, **When** the user e-mails files, **Then** it
   gets them through that interface, as before.
3. **Given** a file with accented, Greek or Japanese letters in its name, **When** it is e-mailed, **Then** the attachment has
   exactly that name and the file's exact content.

---

### User Story 2 - The program says why it cannot do it (Priority: P2)

When there is no default mail app, or it cannot take files, the program says so in its own language and says what to do.

**Why this priority**: today the command ends without a word.

**Independent Test**: no default mail app; a default app that opens only addresses; a file that cannot be read.

**Acceptance Scenarios**:

1. **Given** no default mail app, **When** the command is used, **Then** a message says so and where to choose one.
2. **Given** a default app that takes no files (such as a web browser), **When** the command is used, **Then** a message names
   the app and says what to do.
3. **Given** a selected file that cannot be read, **When** the command is used, **Then** a message names the file and the
   reason, and no message without it is opened.
4. **Given** the mail program reports a failure, **When** the call returns, **Then** the program says that the message was not created;
   it says nothing when the user cancelled.

---

### User Story 3 - No memory damage (Priority: P1)

E-mailing a file with a long name followed by a file with a short one never damages memory.

**Independent Test**: unit checks of the subject text; the old and the new program under page heap with a 200-byte name and `a.txt`.

**Acceptance Scenarios**:

1. **Given** a file with a 200-character name and `a.txt`, **When** they are e-mailed, **Then** the program keeps running and
   the subject lists both names separated by a comma and a space.

---

### User Story 4 - No copies of my files are left behind (Priority: P2)

When the files are handed over in a temporary message file, that file is removed again by the program.

**Independent Test**: a message file older than the limit is gone after the next start or the next use; a foreign file in the
same folder stays.

**Acceptance Scenarios**:

1. **Given** a message file made more than an hour ago, **When** the program starts, ends, uses the command, or an hour passes
   while it runs, **Then** the message file is deleted.
2. **Given** another file in that folder, or the folder replaced by a link, **When** the clean-up runs, **Then** nothing of it is deleted.

### Edge Cases

- Several files with the same name from different subfolders: each is attached.
- More text than a subject can reasonably hold (hundreds of files): the subject is shortened at a whole name; every file is attached.
- Files of more than 150 MB together, too large for any mail service: refused with a message instead of writing gigabytes to the disk.
- The user cancels while a slow (network) file is read: nothing opens, the temporary file is deleted.
- The disk is full: a message, the temporary file is deleted.
- A name ending with a dot or a space is refused as since feature 542.
- Drives and folders with paths longer than 260 characters: the files are read.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The text of the subject MUST be composed without writing outside its memory for every number and length of names.
- **FR-002**: The command MUST use the default mail app of the current Windows user, the one chosen for `mailto`.
- **FR-003**: Another mail program MUST NOT be started or called because it is the registered Simple MAPI client.
- **FR-004**: A default app that is itself a registered Simple MAPI client MUST get the files through its own interface, also when another program is the selected client.
- **FR-005**: Any other default app that opens message files MUST get an unsent message with the subject, the text and all files attached.
- **FR-006**: Names of files MUST arrive exactly, whatever letters they hold; a route that cannot carry a name MUST NOT be used for it.
- **FR-007**: No default app, an app that cannot take files, an unreadable file, a full disk, files over the size limit and a failure of the mail program MUST each
  be reported by Tandem Commander in the language of its user interface; the messages about the app MUST say what to do.
- **FR-008**: A message with only some of the selected files MUST NOT be opened.
- **FR-009**: A temporary message file MUST be in the user's own temporary folder and MUST be deleted by the program once it is an hour old: at its start,
  at its end, at every use of the command and by a timer while it runs. Only files the program itself named MUST be deleted, and never through a link.
- **FR-010**: The program MUST NOT send anything itself, and MUST NOT change any mail or default-app setting.
- **FR-011**: The privacy statement, the manual and the changelog MUST describe the new behaviour.

### Key Entities

- **Default mail app**: the app Windows starts for `mailto`; it has a name, and is either an ordinary program or a Store app.
- **Registered Simple MAPI client**: a program listed for the old mail interface; it may or may not be the default mail app.
- **Message file**: a temporary unsent message (`.eml`) with copies of the selected files.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: With a default mail app that is not the registered Simple MAPI client, 0 calls reach the registered client and the default app gets all selected files.
- **SC-002**: Every attachment read back from the message is byte for byte the selected file, with exactly its name.
- **SC-003**: The program survives the 200-character example in 10 of 10 runs with memory checking on; the version before does not.
- **SC-004**: Every failure named in FR-007 shows exactly one message of the program.
- **SC-005**: After the limit no message file of the program is left; no other file is touched.

## Assumptions

- Assumption (autonomous run): what a real mail app does with an unsent message file is confirmed by a person; the run uses stand-in apps
  in Windows Sandbox and, when possible there, Thunderbird. The maintainer's mail program, accounts and default apps are never opened or changed.
- Assumption (autonomous run): the privacy statement is updated in the same change, as `CLAUDE.md` requires and the item asks ("a check of `PRIVACY.md`"); the maintainer
  is told about the new text.
- Assumption (autonomous run): mail programs differ in the codes they return, so only success and "cancelled by the user" are silent.
