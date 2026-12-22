# Feature Specification: One-time codes at SFTP login, and stronger protection of saved passwords

**Feature Branch**: `531-one-time-code-dpapi`
**Created**: 2026-12-22
**Status**: Draft
**Input**: From backlog item sftp-login-with-a-one-time-code. "When a server asks additional questions at login, such as a one-time code, the plug-in answers each of them with the saved password. Logging in with a second factor therefore always fails, and the password is sent as the answer to a question that did not ask for it. ... Without a Master Password, saved FTP, proxy and SFTP passwords are only scrambled with a published reversible table; with one, the key comes from a weak derivation and nothing ties the data to the Windows account."

## Clarifications

### Maintainer decisions

- "This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20)" - binding
- "Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20)" - not followed (procedure) as an item decision; the same limits apply through the maintainer's `CLAUDE.local.md`
- "Passwords saved from now on are protected with DPAPI (current user) by default; passwords saved before stay readable and are converted when they are next saved (2026-12-20)" - binding
- "The Master Password gets a stronger key derivation; existing configurations keep working and are converted on the next save (2026-12-20)" - binding
- "SFTP shows every keyboard-interactive prompt other than the password to the user (one-time codes, second factor); nothing typed there is saved (2026-12-20)" - binding
- "`PRIVACY.md` is updated in the same change to say how saved passwords are protected (2026-12-20)" - binding

### Session 2026-12-22 (autonomous run)

- Q: When are existing data converted - at the first unlock (*Expected*) or at the next save? → A: at the next save of the configuration (the maintainer's decision, item Decisions)
- Q: Is a password under a Master Password also bound to the Windows account? → A: no; "by default" is the case without a Master Password. A vault locked by a Master Password can be carried to another computer today (Export / Import Configuration, the portable edition); binding it would lose every password of such a user (autonomous run: conservative)
- Q: What does the portable edition do without a Master Password? → A: it stays as it is: the passwords travel with the folder and the program says so once (428, FR-015a). Protection bound to one Windows account would lose them on the next computer. With a Master Password it gets the stronger derivation (autonomous run: conservative, rule of 428)
- Q: Which question counts as "the password"? → A: a single hidden question whose text is a plain request for the password (in English or a common translation of it), asked for the first time in that login. Anything else, also "One-time password" or "New password", is shown; a doubtful text is shown, never answered (autonomous run: conservative)
- Q: The server accepts the key or the password as a first step and then asks for the code? → A: the login goes on on the same connection with the method the server names next (autonomous run: item *Problem* - logging in with a second factor)
- Q: Does a weak Master Password become forbidden? → A: no, the warning stays (autonomous run: conservative)
- Q: A Master Password is marked as used but its check record is missing? → A: treated as no Master Password; the stored passwords stay untouched, and setting the same Master Password again opens them (autonomous run: item *Evidence* 5)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Log in to an SFTP server that asks for a one-time code (Priority: P1)

A user connects to a server with a second factor. The saved or typed password is used for the password question; the code is asked in a window that shows the server's text; the login succeeds.

**Why this priority**: today such servers cannot be used at all and the password is sent where it was not asked for.

**Independent Test**: a test server that logs every answer together with the question it belongs to.

**Acceptance Scenarios**:

1. **Given** a saved password and a server asking for the password and then a code, **When** the user connects, **Then** only the code is asked and the login succeeds.
2. **Given** a server asking for the code first, **When** the user connects, **Then** the password is never sent as the code.
3. **Given** a private key and a server that asks for a code after the key, **When** the user connects, **Then** the code is asked and the login succeeds.
4. **Given** the question is shown, **When** the user cancels, **Then** nothing is sent and the login ends without an error message.
5. **Given** a server that asks for the password only, **When** the user connects, **Then** nothing is asked, as today.

### User Story 2 - Saved passwords cannot be read from a copy of the settings (Priority: P2)

A user without a Master Password saves a password. Somebody who gets the exported configuration, or another Windows user, cannot read it. Passwords saved earlier keep working and get the same protection the next time the settings are saved.

**Why this priority**: the present form can be reversed by anybody with the file.

**Independent Test**: read the stored value with an independent tool; log in with it after a restart.

**Acceptance Scenarios**:

1. **Given** a password saved by 0.6.1, **When** the new version starts and closes, **Then** the login works before and after, and the stored form is bound to the Windows account.
2. **Given** a configuration from another account, **When** the user connects, **Then** the password is asked for and the stored value is not destroyed.

### User Story 3 - The Master Password resists guessing (Priority: P2)

A user with a Master Password keeps using it; guessing it from a copy of the settings costs at least 600 times more than before.

**Independent Test**: settings as 0.6.1 stored them, opened by the new version, then read back independently.

**Acceptance Scenarios**:

1. **Given** a Master Password set in 0.6.1, **When** it is entered in the new version and the settings are saved, **Then** passwords still open and everything is stored in the new form; the old check record is gone.
2. **Given** a Master Password, **When** it is set, changed or removed, **Then** all saved passwords that can be opened follow.

### Edge Cases

- Several questions in one round; none at all (information only).
- Hostile server text: very long, control characters, direction marks, format characters.
- The user takes longer than the operation timeout to type the code.
- The connection is lost, or the user is reconnected: the code is asked again.
- The random generator or the account protection fails: the password is not stored in a weaker form.
- The program an older version is started again with converted settings: it asks for the passwords.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: A single hidden request for the password MUST be answered with the known password, once per login, as today.
- **FR-002**: Every other question MUST be shown with the server's text, naming the server, hidden when the server says so.
- **FR-003**: The server's text MUST be shown as plain text of limited length, without control and direction characters, recognisable as the server's.
- **FR-004**: Cancelling MUST end the login without sending an answer.
- **FR-005**: Nothing typed there may be saved or logged, and the program's and the SSH library's copies of secrets MUST be wiped when released.
- **FR-006**: The time the user needs to answer MUST NOT count into the operation timeout.
- **FR-007**: After a first accepted step the login MUST continue with the method the server names next.
- **FR-008**: Without a Master Password a password saved from now on MUST be bound to the Windows account (installed edition).
- **FR-009**: With a Master Password the key MUST come from a modern derivation with at least 600,000 rounds; tampering MUST be detected.
- **FR-010**: Everything 0.6.1 stored MUST stay readable, and be converted at the next save; what cannot be opened MUST be kept unchanged.
- **FR-011**: ZIP encryption and the import from older programs MUST be unchanged.
- **FR-012**: When a password cannot be protected, it MUST NOT be stored in a weaker form.
- **FR-013**: `PRIVACY.md`, the manual and the changelog MUST describe the change.
- **FR-014**: The plug-in interface MUST NOT change.

### Key Entities

- **Stored password**: one of four forms, recognised by its first byte.
- **Master Password check record**: lets the program recognise the right Master Password.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: All tested second-factor logins succeed (before: none), and the password is sent as the answer to another question 0 times.
- **SC-002**: 100 % of passwords stored by 0.6.1 in the test configurations still open, before and after the conversion.
- **SC-003**: A copy of the settings read under another account gives no password.
- **SC-004**: Unlocking takes under 2 seconds, independent of the number of saved passwords.

## Assumptions

- Assumption (autonomous run): a settings file converted by this version is not expected to open its passwords in an older version.
- Assumption (autonomous run): a check with a real second-factor server is owed to a person and does not block the feature.
- Plug-ins that are switched off or never loaded keep the old form until they next save.
