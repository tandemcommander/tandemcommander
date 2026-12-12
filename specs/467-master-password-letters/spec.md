# Feature Specification: Every letter of a new Master Password counts

**Feature Branch**: `467-master-password-letters`
**Created**: 2026-12-12
**Status**: Draft
**Input**: User description: "Backlog item a-master-password-with-letters-outside-the-system-code-page - implement exactly what it describes (full input: the item's Problem, Evidence, Expected, Notes and the measurement at 5703dc8d)." From backlog item a-master-password-with-letters-outside-the-system-code-page.

## Background

The Master Password (Configuration > Security) protects the passwords the program stores, for
example FTP passwords. Since Open Salamander it is kept as the bytes of the system code page (at most
127 bytes): the protection key and the stored check record (the *verifier*) are derived from those
bytes. A letter the system code page cannot hold becomes a question mark, and a letter with a
"similar" letter in the code page becomes that letter (for example `ā` becomes `a` under the Central
European code page 1250).

Measured at 5703dc8d (Debug x64, code page 1250, probe on the hidden desktop): the Master Password set
to the Cyrillic `Пароль1` was accepted; it was then removed by typing `??????1` - accepted ("You have
deleted your Master Password"). The user believes the stored passwords are protected by a Cyrillic
password, while seven typed characters of which six are question marks open them. The same reading
also makes the confirmation field of the dialog compare the code-page forms: two different Cyrillic
passwords of the same length count as "the same".

Under Windows' system-wide UTF-8 setting (code page 65001) every letter is kept (UTF-8 bytes) and this
defect does not occur.

## Clarifications

### Session 2026-12-12

- Q: Take a new Master Password whole in a new form (UTF-8 bytes with a stored scheme version and a
  migration of existing verifiers), or refuse a new password with a letter the current form cannot
  keep? → A: Refuse it with a message saying so; the stored data, the protection key derivation and
  every existing verifier stay unchanged. A new scheme changes how credentials are protected and what
  is stored (maintainer-owned, stop-rules §1 *Stored data*); *Expected* names the refusal as an
  accepted outcome. (autonomous run: item + conservative)
- Q: Which letters count as "kept"? → A: A letter is kept when the text converted to the system code
  page and back gives exactly the typed text. Question marks for missing letters and "similar"
  replacement letters (best fit) both fail that test. (autonomous run: conservative)
- Q: What happens to a Master Password an earlier version already stored with lost letters? → A: It
  keeps working exactly as before: a password typed to open, change or remove the Master Password is
  read as before (the lossy code-page form), so the same typed text still matches. Only a *new*
  password is checked. (autonomous run: item - "A Master Password set by an earlier version keeps
  working")
- Q: Should the owner of such an existing weak Master Password be told? → A: Yes, once per run, when
  it is entered in the Enter Master Password dialog (the dialog the program and the plug-ins show to
  unlock the stored passwords); a warning stores nothing, so it is not a *Stored data* question.
  (autonomous run: review 1 SHOULD finding, severity 5 - fixed in the feature, stop-rules rule 11)

### Maintainer decisions

The item has no `## Decisions` section; there are no maintainer decisions.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A new Master Password with a letter the system cannot keep is refused (Priority: P1)

A user on a system with code page 1250 (or 1252, …) opens Configuration > Security, ticks *Use Master
Password* (or clicks *Change Master Password*) and types a new password containing a Cyrillic, Greek,
Asian or other letter the system code page cannot hold exactly. On OK the program tells the user that
the password contains a letter it cannot keep, and does not set it. The dialog stays open with the
new-password field marked; nothing is stored.

**Why this priority**: the security defect of the item - a password weaker than the user believes.

**Independent Test**: the probe row that sets `Пароль1` under code page 1250 - refused with the new
message, no Master Password set.

**Acceptance Scenarios**:

1. **Given** no Master Password and code page 1250, **When** the user sets `Пароль1` (typed twice) and
   presses OK, **Then** a message says the password has a letter the program cannot keep, the dialog
   stays open, and no Master Password is set.
2. **Given** code page 1250, **When** the user sets a password with a letter that only has a "similar"
   letter in the code page (`Heslo-ā1`), **Then** it is refused the same way.
3. **Given** code page 1250, **When** the user sets a password of letters the code page holds
   (`Příliš-žluťoučký1`, `Probe!Pass1234`), **Then** it is set as before and the same typed text
   removes it later.

---

### User Story 2 - The confirmation must be exactly the same text (Priority: P2)

When the new password and its confirmation differ in any letter, the OK button stays disabled, also
when both differ only in letters the code page cannot hold.

**Why this priority**: the same lossy reading; it lets a mistyped confirmation through, but the
refusal of Story 1 already stops such a password from being stored, so the harm is smaller.

**Independent Test**: probe row - new `Пароль1`, confirmation `Парель1`: OK disabled.

**Acceptance Scenarios**:

1. **Given** the change dialog, **When** the new password is `Пароль1` and the confirmation `Парель1`,
   **Then** OK is disabled.
2. **Given** the change dialog, **When** both fields hold the same text, **Then** OK is enabled (as
   before; empty fields with no Master Password keep OK disabled as before).

---

### User Story 3 - A Master Password set by an earlier version keeps working (Priority: P1)

A user who set a Cyrillic Master Password with an earlier version (stored as question marks) updates
the program. Typing the same Cyrillic password still opens, changes and removes the Master Password.

**Why this priority**: compatibility (constitution principle II); losing access to the stored
passwords is data loss.

**Independent Test**: probe row - the Master Password `??????1` is set (the bytes an earlier version
stored for `Пароль1`), then removed by typing `Пароль1`: accepted.

**Acceptance Scenarios**:

1. **Given** a Master Password stored by an earlier version from `Пароль1`, **When** the user types
   `Пароль1` to enter, change or remove it, **Then** it is accepted as before.

---

### Edge Cases

- A new password with a lost letter **and** longer than 127 bytes: the lost-letter message is shown
  first; fixing it may then show the existing "too long" message.
- Under the UTF-8 code page (65001) every letter is kept: Cyrillic, CJK and emoji passwords are set as
  before (within 127 bytes). A lone surrogate code unit (not a letter, only pasted from broken text)
  cannot be kept and is refused.
- A double-byte code page (932 Japanese, …): letters of that code page are kept and accepted.
- The empty new password (removing the Master Password from the change dialog) is unchanged.
- The settings import's typed old-program Master Password is an *entered* password (checked against
  the old program's verifier): it is read as before.
- The weak-password question ("insecure password") is asked after the lost-letter check, as before
  after the length check.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: When a new Master Password is set or changed, the program MUST refuse it when any of its
  characters is not kept exactly by the form the password is stored in (the system code page): the
  typed text converted to that form and back must equal the typed text.
- **FR-002**: The refusal MUST show a message that says the password contains a letter the program
  cannot keep in the current system settings, suggests using other letters, and leaves the dialog open
  with the new-password field focused; nothing is stored or changed.
- **FR-003**: A new password that is kept exactly MUST produce the same bytes as before this feature
  (the same key, the same verifier, the same bytes a later entry of the same text gives).
- **FR-004**: A password typed to enter, change (current password) or remove the Master Password, and
  the old program's Master Password typed in the settings import, MUST be read exactly as before, so a
  Master Password set by an earlier version keeps working.
- **FR-005**: The change dialog MUST enable OK only when the new password and its confirmation are the
  same text character for character (not the same code-page form).
- **FR-006**: The decision "is this text kept exactly in this code page" MUST be a pure rule testable
  without the user interface, with unit checks for code pages 1250, UTF-8 and (when installed) 932.
- **FR-007**: The user manual page of the change dialog MUST say which passwords are refused (a letter
  the system cannot keep, more than 127 bytes).
- **FR-008**: The new messages MUST be translated for every enabled language as the project's
  translation process does.
- **FR-009** (review 1): When an existing Master Password is entered in the Enter Master Password
  dialog and its typed text contains a letter the system code page cannot keep, the program MUST, once
  per run, tell the user that the password is weaker than it looks and where to choose a new one. The
  password is accepted as before; nothing is stored or changed.

### Key Entities

- **Master Password**: the user's text; kept as the system code-page bytes (at most 127); the key and
  the verifier are derived from these bytes. Unchanged by this feature.
- **Verifier**: the stored check record of the Master Password. Unchanged by this feature (no new
  version, no migration).

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Under code page 1250, setting `Пароль1` is refused in 100% of attempts and no Master
  Password is stored (probe row; before: accepted, and `??????1` removed it).
- **SC-002**: Passwords of letters the code page holds are set and removed with the same text in every
  probe row (ASCII, Czech).
- **SC-003**: A Master Password stored from `??????1` (as an earlier version stored `Пароль1`) is still
  accepted when `Пароль1` is typed.
- **SC-004**: Under the UTF-8 code page (manifest copy), `Пароль1` is set, and typing `??????1` to
  remove it is refused as a wrong password.
- **SC-005**: Unit checks of the rule pass (`saltests`, 0 failed).

## Assumptions

- Assumption (autonomous run): the system code page is the program's process code page (`CP_ACP`),
  which is what every existing Master Password read uses.
- Assumption (autonomous run): an existing Master Password with lost letters stays as weak as it was;
  strengthening it needs the user to choose a new password (which is now checked). The user is told
  so once per run when such a password is entered (FR-009, added after review 1); a new scheme or a
  migration is the maintainer's decision (stop-rules §1 *Stored data*) and is not part of this
  feature.
- `PRIVACY.md` describes the protection (AES-256 from the Master Password) - unchanged, no public claim
  changes.
