# Feature Specification: Git Client - clear sign-in errors, credential storage and a password prompt

**Feature Branch**: `457-git-sign-in-credentials`
**Created**: 2026-12-07
**Status**: Draft
**Input**: Backlog item `git-client-sign-in-errors-and-credentials` (backlog/items/git-client-sign-in-errors-and-credentials/desc.md) - implement exactly what it describes. From backlog item git-client-sign-in-errors-and-credentials.

## Clarifications

### Maintainer decisions

Carried word for word from the item's `## Decisions` (2026-12-07):

- One item for all four findings (error texts and the missing askpass line, the flicker of the progress window, the credential storage view, entering and storing credentials) - the maintainer wants them solved together (2026-12-07) - binding
- The error messages shown to the user must be meaningful for an end user; the internal askpass program must never show (2026-12-07) - binding
- The Git Client must clearly show how Git stores passwords (wincred, Git Credential Manager, others) and which credential manager is used (2026-12-07) - binding
- The Git Client must let the user enter, replace and update missing or invalid credentials and save them in the credential manager in use (2026-12-07) - binding
- When Git uses no credential manager, the Git Client asks for the credentials itself in a pop-up window, on the fly, and they are used for the operation (2026-12-07) - binding
- Implement a credential storage subsystem of the plug-in itself, which the user can choose to store credentials in; it must be safe within what is possible, and protected (2026-12-07) - binding
- The plug-in has a complete settings page where the credentials stored by the plug-in can be entered and changed; the user must always see clearly where credentials are stored and how to update or change them (2026-12-07) - binding
- The portable edition must be handled (2026-12-07) - binding
- Dedicated security agents analyse the design and the implementation and run several rounds of checks; several independent reviews by independent agents, each with its own brief and point of view, verify everything in detail (2026-12-07) - binding (followed as the run's review procedure, in addition to the run's own refute-first review; the run's own procedure stays)
- The goal is stability, function and security (2026-12-07) - binding
- The plug-in's own credential store is a file in the plug-in's data folder, encrypted with DPAPI for the current Windows user (CryptProtectData); the portable edition keeps it in its own data folder and writes nothing into the system; entries moved to another computer or user cannot be read and must be entered again, and the user is told so - the maintainer chose it over the Windows Credential Manager and over a master password (2026-12-07) - binding
- The run updates PRIVACY.md in the same change: what the plug-in stores, where, and how it is protected, citing reachable code; the maintainer reviews it before the release (2026-12-07) - binding
- Git reaches the plug-in's password dialog through a small new askpass program of the Git Client plug-in (in the plug-in's folder, e.g. tcgitaskpass.exe), built, signed and packaged with the plug-in's other files (installer and portable ZIP), which only passes the question to the running Git window over a private local channel (2026-12-07) - binding

### Session 2026-12-07 (autonomous run)

- Q: Which of the item's two storage options for the plug-in's own store applies ("DPAPI or the Windows Credential Manager under the plug-in's own target names", *Expected* 6)? → A: a DPAPI-encrypted file in the plug-in's data folder (the maintainer's decision, item Decisions)
- Q: Does the plug-in ever probe whether Git Credential Manager holds a credential? → A: no - asking Git Credential Manager may refresh a sign-in over the network or open its own window; the view says "Git Credential Manager signs in when needed" and only helpers known to be local (the plug-in's store, `wincred`, `store`, `cache`) are asked whether they hold one (autonomous run: conservative - no new network communication)
- Q: In "Git's own setup" mode, how is a credential the user ticked "Remember in the Git Client's store" for used later? → A: the Git Client's helper is given as the last helper of every command the Git Client starts (after the user's helpers and after 449's neutralizing entries); it answers "get" only from its own entries; a tick is a pending entry of that run, host and user that becomes an entry only when Git sends "store" for the same run (the server accepted it); every other "store" is ignored (only a same-secret store of an existing entry updates its last use), so the store never copies another helper's secrets (autonomous run: recommended - independent analysis agent, the maintainer's instruction of 2026-12-07)
- Q: When the server refuses a credential that came from the Git Client's store (Git sends "erase"), what does the store do? → A: it keeps the entry and marks it refused (only when protocol, host and user match, and the password too when Git sends it); a refused entry is not served again until the user replaces it or confirms it on the options page; the dialog then says the stored password was refused and prefills the user name (autonomous run: recommended - independent analysis agent; FR-025)
- Q: Where does the per-repository sign-in view live? → A: a separate "Sign-in" dialog (a list of the remotes, a details text for the selected one, buttons Enter / Replace, Remove, Use Git Credential Manager), opened from a "Sign-in..." button in Repository Settings next to Remotes... and Identity..., from the repository menu, and from a sign-in failure; the Git Client's Options get a "Passwords" page (the mode, the global helpers, the store file and its protection, the store's entries with Add / Edit / Delete held until OK) (autonomous run: recommended - independent analysis agent)
- Q: Which file does "Use Git Credential Manager" write, and what happens to an existing helper there? → A: the user chooses the user's Git configuration (preselected) or this repository (disabled for an untrusted repository) in the confirmation; the write goes through `git config` and replaces every `credential.helper` line of that file (`--replace-all`), URL-specific `credential.<url>.helper` lines stay; the confirmation names the file, each line removed and the line added; when a helper of an earlier level would still answer first, the confirmation says so; Git Credential Manager not installed (a local `git credential-manager --version` fails) is refused (autonomous run: recommended - independent analysis agent)
- Q: May background fetches use the Git Client's store? → A: yes - the Git window binds "background" to the run's channel secret (the helper cannot claim otherwise); in the background the store answers only "get" from entries that are not refused, and the password dialog never opens; the store's last-use times are written at most once a day per entry or with the next real change (autonomous run: recommended - independent analysis agent)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A sign-in failure says what happened and what to do (Priority: P1)

A user pulls from an HTTPS remote that needs a password Git does not have. Today the failure window
shows Git's raw lines, including a line about a program that does not exist, and a message that
blames the server. After this feature the failure says, in plain words, that Git has no password
for that host and no credential manager that can ask, names the storage Git uses, and offers the
ways out; no internal mechanism is ever shown.

**Why this priority**: the maintainer met it; it blocks every network operation of such a user and
nothing in the program explains it.

**Independent Test**: a pull against a local remote that answers 401, with no credential helper and
no password prompt possible (a background fetch): the failure view, its output, Copy and the
command log contain no line naming the plug-in's internal programs, and the message names the
missing credential and the storage in use.

**Acceptance Scenarios**:

1. **Given** a remote that needs a password and no helper that holds one, **When** an operation runs
   where nobody can be asked (a background fetch), **Then** the failure says Git has no password for
   `<host>` and how to provide one, and no text names an internal program.
2. **Given** credentials that were sent and refused by the server (HTTP 401/403, "Authentication
   failed"), **When** the operation ends, **Then** the failure says the stored credentials for `<host>`
   were refused and offers to replace them.
3. **Given** an SSH remote with an unknown host key or a key that needs a passphrase with no agent,
   **When** nobody can be asked, **Then** the failure says that in plain words.

---

### User Story 2 - The failure window does not flicker (Priority: P1)

A failure stays on screen until the user closes it. Today the whole window repaints every second
(every 100 ms with the pointer over it). After this feature it repaints only what changes.

**Why this priority**: visible on every failure; cheap to fix; found by measurement.

**Independent Test**: the pixel-marker probe: markers painted into the failure view's controls stay
for at least 5 s; a running operation still updates its phase, bar and time.

**Acceptance Scenarios**:

1. **Given** a failure view left open, **When** 5 s pass, **Then** no control of the window repaints.
2. **Given** a running operation, **When** its phase or time changes, **Then** those parts update.

---

### User Story 3 - The user sees where Git keeps passwords (Priority: P1)

A user wants to know how Git signs in to a remote. The Git Client shows, for the repository and
each remote host, which credential manager Git uses (Git Credential Manager, Windows Credential
Manager through `wincred`, a plain file through `store`, a memory cache, the Git Client's own store,
another program, or none), from which configuration level and file, whether it can ask for a
password, where the secrets are kept, and - for the local ones - whether a credential is stored for
the remote's host and user. A secret is never shown.

**Why this priority**: without it the user cannot tell why Git does not sign in, nor where to fix it.

**Independent Test**: repositories with `credential.helper` set to `manager`, `wincred`, `store`,
none, at global and local level: the view names each correctly with its level and file.

**Acceptance Scenarios**:

1. **Given** `credential.helper=wincred` in the global configuration, **When** the user opens the
   repository's sign-in view, **Then** it shows "Windows Credential Manager (wincred), from the user's
   Git configuration <file>", "cannot ask for a password", and whether a credential is stored for the
   remote's host and user.
2. **Given** no helper at all, **Then** the view says that Git keeps no passwords and the Git Client
   will ask for them, and offers to choose a storage.
3. **Given** Git Credential Manager, **Then** the view says it signs in when needed (it may open its
   own window) and does not ask it whether it holds a credential.

---

### User Story 4 - The user enters, replaces, updates or removes a credential (Priority: P1)

From the sign-in view and from a sign-in failure, the user enters a user name and a password or
token for a remote, and the Git Client gives it to the storage Git uses; the user can replace or
remove a stored credential the same way, and switch to Git Credential Manager.

**Why this priority**: the maintainer's decision; it is the way out of User Story 1.

**Independent Test**: with `store` (a fixture file) as the helper: *Enter* stores the entry in the
file, *Remove* erases it, and a following fetch against the 401/200 fixture server signs in.

**Acceptance Scenarios**:

1. **Given** a remote whose stored password was refused, **When** the user chooses *Replace* from the
   failure and enters a new token, **Then** the storage holds the new one and a retry succeeds.
2. **Given** a helper, **When** the user removes the credential for the remote, **Then** the helper no
   longer holds it.
3. **Given** no helper, **When** the user chooses Git Credential Manager in the view, **Then** after a
   confirmation that names the file it changes, the user's Git configuration uses it.

---

### User Story 5 - Git asks through the Git Client's own window (Priority: P1)

When Git needs a credential that no helper provides (no helper, or one that cannot ask), the Git
Client shows its own dialog in the Git window: the host and user are named, the user types the
password or token (and the user name when Git asks for it), and the operation continues with it.
The dialog says where Git will keep it (the helper in use) or, with no helper, offers to remember it
in the Git Client's own store. An SSH passphrase or an unknown host key is asked the same way. A
background fetch never asks.

**Why this priority**: the maintainer's decision; without it a user without a credential manager
cannot use HTTPS remotes from the Git Client at all.

**Independent Test**: on the hidden desktop the probe answers the dialog by window messages: a pull
against the fixture server that accepts one user and password succeeds; Cancel in the dialog fails
the operation with "the sign-in was cancelled"; a background fetch never opens the dialog.

**Acceptance Scenarios**:

1. **Given** no helper, **When** a pull needs a password, **Then** the dialog appears in front of the
   Git window naming the host and user; OK continues the pull with the typed password.
2. **Given** the dialog, **When** the user cancels, **Then** the operation ends with "The sign-in was
   cancelled." and nothing is stored.
3. **Given** a background fetch, **When** Git needs a password, **Then** no dialog appears and the
   fetch fails quietly as before.
4. **Given** a process that is not a Git run of this Git window, **When** it tries to use the
   dialog channel, **Then** it gets no answer and no dialog appears.

---

### User Story 6 - The Git Client's own credential store (Priority: P2)

The user can choose that the Git Client keeps the credentials itself: encrypted for the Windows user
in a file in the program's data folder (the portable edition: its own data folder). The Git Client's
options have a page listing the stored entries (host, user, last used, refused) where the user adds,
edits, replaces and deletes them; the page says where the file is and what it means to move it to
another computer or user (the entries cannot be read there and must be entered again).

**Why this priority**: the maintainer's decision; depends on the dialog (US5) and the view (US3).

**Independent Test**: with the store chosen, an entry added on the page is used by a fetch against
the fixture server; the file contains no secret in readable form; a file copied to another user
profile (simulated by a corrupted blob) is reported as unreadable, never silently emptied.

**Acceptance Scenarios**:

1. **Given** the store chosen, **When** a pull needs a password and the store holds it, **Then** the
   pull signs in without asking.
2. **Given** a stored entry the server refused, **When** the next operation needs it, **Then** the
   entry is marked refused, the dialog asks for a new one, and the new one replaces it.
3. **Given** the options page, **When** the user deletes an entry, **Then** it is gone from the file.
4. **Given** a store file that cannot be decrypted (another user or computer), **When** the page
   opens, **Then** it says so and offers to start a new store, keeping the unreadable file aside.

---

### Edge Cases

- A password typed in the dialog contains non-ASCII characters, quotes, `=` or line breaks: passed
  to Git exactly; a line break is refused (Git's credential protocol cannot carry it).
- Two operations of two tabs ask at the same time: one dialog at a time per Git window, each naming its tab.
- The Git window closes or the plug-in unloads while Git waits in the dialog: the dialog closes,
  Git gets no answer, the operation fails; nothing hangs.
- The askpass program is started without the Git window (a stale environment, another program): it
  answers nothing and exits; no dialog.
- The store file is damaged, locked, read-only, or on a full disk: reported, never overwritten with
  an empty store; the previous file stays until the new one is complete.
- A remote URL with a user name: the user name is shown and prefilled; a password in a URL stays
  refused (449).
- The user cancels a "Use Git Credential Manager" confirmation: nothing changes.
- Git Credential Manager is chosen but not installed: refused with a message.
- `credential.useHttpPath`, `credential.<url>.helper` and an empty `credential.helper=` that resets
  the list are honoured when the view names the helpers in effect.
- An untrusted repository (449 *Open Safely*) never runs a repository-local helper; the view says
  the local helper is not used.

## Requirements *(mandatory)*

### Functional Requirements

**Error texts (US1)**

- **FR-001**: No text the user reads (the failure note, a message box, the strip, the progress
  window's output, Copy, the command log, a bug report) MUST contain a line naming the plug-in's own
  internal programs or variables (the askpass program, the former missing-program blocker).
- **FR-002**: A failure caused by a missing credential (Git could not read a user name or password,
  terminal prompts disabled, askpass gave nothing) MUST say that Git has no credential for the host,
  name the credential storage in use (or none), and offer the next step (enter the credential, open
  the sign-in settings).
- **FR-003**: A failure where the server refused sent credentials (HTTP 401/403 after credentials,
  "Authentication failed", "Invalid username or password") MUST say that the credentials for the
  host were refused and offer to replace them.
- **FR-004**: SSH failures MUST be told apart: unknown or changed host key, permission denied for the
  key, a key passphrase that could not be asked; each with its own plain text.
- **FR-005**: The classification MUST be a pure rule with unit checks over Git's real message forms
  (Git 2.41 to 2.51, Git Credential Manager, OpenSSH).

**Flicker (US2)**

- **FR-006**: The progress window MUST repaint only what changed: a failure or success view left
  open MUST not repaint any control while nothing changes, with or without the pointer over it.

**Credential view (US3)**

- **FR-007**: The Git Client MUST show, for the open repository and each of its remotes, the
  credential helpers in effect for that remote's URL in Git's order, each with its kind, the
  configuration level (system, global, local, worktree, command) and file, whether it can ask the
  user, and where it keeps secrets.
- **FR-008**: For helpers known to keep secrets locally (the Git Client's store, `wincred`, `store`,
  `cache`) the view MUST say whether a credential is stored for the remote's host and user, without
  reading or showing the secret to the user and without any network access; for Git Credential
  Manager and unknown programs it MUST say that they decide themselves.
- **FR-009**: The Git Client's options MUST show the same for Git's global configuration.

**Enter, replace, update, remove (US4)**

- **FR-010**: The user MUST be able to enter a user name and password or token for a remote and have
  it stored in the storage Git uses (all helpers in effect, as Git itself stores a working
  credential), to replace it, and to remove it; secrets MUST pass to Git only through its standard
  input, never through a command line or an environment variable.
- **FR-011**: The user MUST be able to switch the user's Git configuration (preselected) or the
  repository's (not for an untrusted repository) to Git Credential Manager after a confirmation naming
  the file, every `credential.helper` line it replaces and the line it adds; URL-specific helper lines
  stay; nothing is written without that confirmation; Git Credential Manager not installed is refused.
- **FR-012**: A failure of FR-002 / FR-003 MUST offer these actions directly.
- **FR-012a**: The per-repository view and its actions MUST be one "Sign-in" dialog (the remotes, the
  selected remote's details, Enter / Replace, Remove, Use Git Credential Manager), opened from
  Repository Settings, the repository menu and a sign-in failure.

**Asking on the fly (US5)**

- **FR-013**: When Git (or SSH) needs a credential in a foreground operation and no helper provides
  one, the Git Client MUST ask in its own dialog in front of the Git window, naming the host, the
  user (prefilled) and the tab, with a masked field; OK continues the operation with the answer,
  Cancel ends it with "The sign-in was cancelled.".
- **FR-014**: The dialog MUST say where the credential will be kept (the helpers in use) or, with no
  helper, offer to remember it in the Git Client's store (off by default). A ticked box is remembered
  only when Git reports the credential worked (Git's "store" for that run); the Git Client's helper,
  given last on every command, then answers "get" for that host and user only from its own entries.
- **FR-015**: The question MUST reach the Git window only through the plug-in's askpass program and a
  private local channel that admits only processes of a running Git run's own job, of the current
  user, carrying that run's unguessable secret (no remote clients, no other users); any other caller
  MUST get no answer; the askpass MUST verify that the channel belongs to the plug-in's process
  before it sends anything. (A program of the same user that deliberately enters the job is not kept
  out - the same limit as Windows Credential Manager; security round 1, F7.)
- **FR-015a**: The Git Client's store MUST answer, store and mark refused only for the hosts of the
  run's own remotes (after URL rewriting); an untrusted repository MUST get neither the Git
  Client's store nor its dialog, and its transport settings (`http.*`, a remote's proxy, URL
  rewriting) MUST keep every credential helper from answering (security round 1, F1, F4).
- **FR-016**: A background operation MUST never ask; it fails without a dialog and without the
  internal-program noise of FR-001. It may use the Git Client's store (entries not refused); the
  Git window, not the helper, decides that a run is a background run.
- **FR-017**: SSH questions (key passphrase, unknown host key yes / no) MUST be asked the same way in
  the foreground; in the background they fail at once (455: never wait on a hidden console).
- **FR-018**: The user's own askpass (`GIT_ASKPASS`, `core.askPass`, `SSH_ASKPASS` in the foreground)
  MUST keep priority, as in 449 / 455.
- **FR-019**: A closing Git window, an unloading plug-in or a cancelled operation MUST close an open
  dialog and end the waiting Git without a hang.

**The Git Client's store (US6)**

- **FR-020**: The user MUST be able to choose, in the Git Client's options, where the Git Client keeps
  credentials: Git's own setup (default) or the Git Client's store.
- **FR-021**: The store MUST be one file in the program's user data folder (the portable edition:
  its own data folder), its content encrypted with DPAPI for the current Windows user; it MUST hold
  per entry the protocol, host, (path,) user name, the secret, the time of last use and a refused
  mark, and nothing in readable form but its format header.
- **FR-022**: The store MUST be written through a temporary file and a safe replace; a damaged or
  unreadable file MUST never be overwritten silently (kept aside and reported).
- **FR-023**: Git MUST use the store only for commands the Git Client starts (given per command, never
  written into a Git configuration file): with "the Git Client's store" chosen it is the only helper
  (the list is reset for the command), with "Git's own setup" it is the last helper and answers only
  from its own entries. Only the Git window reads and writes the store file.
- **FR-024**: An options page MUST list the entries (host, user, last used, refused) and let the user
  add, edit, replace and delete them (changes held until OK, written at once with a safe replace,
  Cancel discards them), and MUST say where the file is, how it is protected and what moving it to
  another computer or user means.
- **FR-025**: A credential the server refused MUST be marked refused in the store (protocol, host and
  user match; the password too when Git sends it) and not offered again until the user replaces or
  confirms it; it is never deleted by a refusal.

**Safety (all)**

- **FR-026**: No secret MUST ever reach a log, the command log, the output pane, a bug report, a
  history, the clipboard, a window title or text other than the masked field, or a process command
  line; buffers that held a secret MUST be wiped after use.
- **FR-027**: `PRIVACY.md` MUST describe what is stored, where and how it is protected, and the local
  channel, citing reachable code.
- **FR-028**: Every new or changed text MUST be in the Git Client's language module, translated
  for every enabled language.

### Key Entities

- **Credential helper in effect**: one entry of Git's helper list for a URL - its value, kind
  (Git Credential Manager, wincred, store, cache, the Git Client's store, other, reset), level, file,
  can-ask, secret location.
- **Credential request**: what Git asks (protocol, host, path, user name; or an SSH prompt) and the
  tab and run it belongs to.
- **Store entry**: protocol, host, optional path, user name, secret, last used, refused.
- **Store file**: a format header and one encrypted blob of all entries.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: In the 401 fixture (background run), no user-visible text names an internal program
  (0 occurrences in note, output, Copy, command log), and the message names the host and the
  storage.
- **SC-002**: A failure view left open repaints no control for 5 s (pixel markers kept), where today
  every control repaints once a second.
- **SC-003**: For the five helper setups (manager, wincred, store, none, the Git Client's store) the
  view names the helper, level and file correctly (5 of 5).
- **SC-004**: With no helper, a pull against the fixture server succeeds after one answer in the
  dialog; Cancel fails it in under 2 s; a background fetch opens 0 dialogs.
- **SC-005**: A foreign process connecting to the channel gets no answer (0 dialogs, 0 bytes).
- **SC-006**: The store file contains none of the test secrets in readable form (UTF-8 and UTF-16
  search: 0 hits); a damaged file is reported and kept aside.
- **SC-007**: Independent security reviews find no open issue of severity 4 or more.

## Assumptions

- Assumption (autonomous run): Git for Windows calls `GIT_ASKPASS` / `core.askPass` / `SSH_ASKPASS`
  in that order and passes the prompt text as the program's argument; OpenSSH honours
  `SSH_ASKPASS_REQUIRE=force` (verified in the implementation by measurement).
- Assumption (autonomous run): the user's Git configuration is changed only by the explicit
  "Use Git Credential Manager" action; everything else is given per command.
- Assumption (autonomous run): Git Credential Manager's own sign-in windows are left as they are
  (451 already shows "Git is waiting in another window").
- Out of scope: storing SSH keys or passphrases in the Git Client's store (the SSH agent stays the
  place for them); a master password (the maintainer chose DPAPI only).
