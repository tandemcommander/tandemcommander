# Feature Specification: Git Client sign-in and password storage after an independent security audit

**Feature Branch**: `458-git-credential-security-audit`
**Created**: 2026-12-08
**Status**: Draft - autonomous run of `/tandem-backlog-implement`
**Input**: Backlog item `git-client-sign-in-security-audit` (`backlog/items/git-client-sign-in-security-audit/desc.md`) - "Git Client security and stability audit of sign-in and password storage". The maintainer (2026-12-08, in the session, AFK) asked for an independent audit by at least five reviewers of separate areas, the new password storage and its management first, and for every defect found that concerns the Git Client to be fixed in this run, whatever its severity - no new functionality. From backlog item git-client-sign-in-security-audit.

## How to read this specification

- **What it is.** The defects an eight-reviewer audit found in the Git Client plug-in at
  `25a60858`, mainly in the sign-in channel, the password store and the *Sign In...* dialog
  that feature 457 added. Each finding has an id `R<area>-<n>` used everywhere in this feature
  (fix-log, tests, probe rows, reviews); the number in parentheses is the reviewer's severity
  (0-10). Areas: **R1** the askpass channel (named pipe), **R2** the DPAPI password store and
  the *Passwords* page, **R3** which password goes to which server, **R4** Git configuration,
  trust and the *Sign In...* dialog's Git calls, **R5** the askpass program and SSH, **R6**
  secrets in memory and in visible text, **R7** windows, threads and unload, **R8** process
  plumbing and regressions of feature 455.
- **Source of truth.** `evidence/FINDINGS.md` lists every finding with its site, scenario and
  proposed fix; the reviewers' harnesses, scripts and logs are copied to `evidence/R1` ..
  `evidence/R8`. This specification says what the finished plug-in does; it does not repeat
  the reproductions.
- **Measured at `25a60858`**: baseline `build.cmd` BUILD SUCCEEDED, saltests 647,760 checks,
  0 failed. Reproduced by the reviewers: empty SSH passwords from a checkout / reset that reaches
  the remote (R5-1: 6 empty sign-ins per connection, 78 in one LFS reset, against a local
  logging SSH server), the same in the background fetch with a user's ssh command (R5-2), a
  squatter pipe instance passing the askpass's server check (R1-2), the FAT stand-in owner that
  makes the store's left copies unrecoverable (R2-1), a Low-integrity process pinning server
  threads (R1-1), Git's request shapes for ports, encoded user names, upper-case hosts and
  path-scoped helpers (R3, R4), freed unwiped secret copies (R6). Refuted by the reviewers: a
  password sent to a host other than the one it belongs to; a program named by an untrusted
  repository run by any sign-in path; binary planting; request injection into `git credential`.

## Clarifications

### Maintainer decisions

- (none in the item; the maintainer's instruction in the session is recorded in the item's
  *Notes*: every Git Client finding is fixed in this run whatever its severity, nothing goes to
  *Inbox*; no new functionality - only defects and design errors and their fixes.)

### Session 2026-12-08 (autonomous run; the maintainer AFK - a decision agent decided for them)

The full decisions with their constraints are in `decisions.md` (binding for plan and tasks).

- Q: R3-5, a redirect target's 401 marks the redirecting remote's entry refused - fix? → A: Not a
  defect: Git sends `erase` for that credential; refused is gentler than Git's own helpers
  (delete) and heals through FR-036. (decision agent, Q1)
- Q: R1-2, close pipe-instance squatting by a label only or also by a challenge in the askpass
  protocol? → A: The label only, at the server's own integrity level; a same-level process can
  read the token from Git's environment, so a challenge adds nothing; the F2 claim is corrected.
  (decision agent, Q2)
- Q: R2-2, a portable store used by one account on two computers? → A: a per-computer file name
  with a one-time adoption of the old account-only file when it decrypts here; an old file that
  does not decrypt is never touched. (decision agent, Q3)
- Q: R3-4, a 403 to the stored password in the background? → A: pause that tab's background
  fetch in memory until a foreground success; never mark the entry refused on a 403.
  (decision agent, Q4)
- Q: R8-2 vs R5-2, how to end ssh without killing a write step? → A: one refusal function; network
  and background runs end the job; write runs answer "no" for https and end only the verified
  asking ssh processes for SSH; never the job. (decision agent, Q5)
- Q: R7-2, how modal is a sign-in question? → A: thread-modal (every enabled top-level window of
  the Git window's thread disabled while it is shown). (decision agent, Q6)
- Q: Do the five older Git Client backlog items join this run? → A: No - only this audit's
  findings; the closing report names them. (decision agent, Q7)
- Q: R6-1, wipe every conversion or secret-only variants; correct the 457 documents in place? →
  A: wipe every conversion; forms read a secret field's text only when asked; correct the 457
  contracts in place with a "Corrected by feature 458" note. (decision agent, Q8)
- Q: Which findings are not defects? → A: R3-5, R6-8, R8-7 (the comment is corrected), R8-8 (b),
  the "Stored for" user name part of R6-7. (decision agent, Q9)
- Q: What time limit ends a non-interactive Git call of the Sign-In dialog or the Passwords page
  (configuration reads, `--version`, `credential fill`)? → A: 30 s in the Git window (the
  reviewer's proposal), 10 s for the Passwords page's reads on its worker; `approve` / `reject`
  have no automatic limit but the dialog's Cancel ends them. (autonomous run: recommended)
- Q: How much may the ssh handling of FR-001 add to a local write run (stage, commit)? → A: at
  most one extra short Git process per run (the sshCommand and askPass queries merged into one
  `git config` call); the time is measured before / after and recorded. (autonomous run:
  conservative)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - SSH never sends empty passwords (Priority: P1)

A user whose repository uses an SSH remote on a server that accepts passwords (self-hosted
GitLab, Gitea, a NAS) switches a branch, resets, merges or lets the background fetch run. Git
may reach the server by itself (a Git LFS download, a partial clone's missing object, a hook)
when no sign-in question can be shown. Today ssh then signs in with an empty password up to
six times per connection, which locks accounts (PAM faillock, fail2ban). After the fix no run
of the plug-in ever lets ssh send an empty password: a run that cannot ask runs ssh in batch
mode, and a question that is refused, cancelled or left unanswered ends ssh before it can
retry.

**Why this priority**: severity 7 and 6, reproduced; the damage (a locked account) happens on
the server, without warning, and the user cannot prevent it.

**Independent Test**: against a local logging SSH server that accepts passwords, run the
plug-in's exact checkout / reset / background-fetch command lines on a partial clone and an
LFS clone; the server log shows 0 empty sign-in attempts (78 before).

**Acceptance Scenarios**:

1. **Given** a blobless clone over SSH, **When** a branch is switched, **Then** the server
   receives no password attempt.
2. **Given** `core.sshCommand` set and the background fetch on, **When** a fetch runs, **Then**
   the server receives no empty password.
3. **Given** a password question from ssh, **When** the user cancels it, the window closes or
   the question cannot be shown, **Then** ssh ends without sending a password, and a write
   step that was running is not killed half-way (Git fails cleanly, no `index.lock` is left).

---

### User Story 2 - Stored passwords are never lost and never answered from a stale copy (Priority: P1)

The password store keeps left-over copies of an interrupted write and recovers the newest one.
On FAT / exFAT (portable sticks) the owner check fails for every copy, so recovery never works
and the copy holding the newest passwords is deleted two writes later. A copy that this
account cannot decrypt is deleted too. A portable store used by one domain account on two
computers is set aside by each computer in turn. After the fix the newest readable content
always survives, an unreadable copy is never deleted, and a store made on another computer is
never replaced or set aside without the user's explicit choice.

**Why this priority**: severity 6 (data loss) in the area the maintainer named first.

**Independent Test**: the store harness scenarios S2 / S3 (FAT stand-in owner) and S4
(undecryptable newer copy) fail before and pass after; S5 (an access-denied lock file) no longer
waits 10 s.

**Acceptance Scenarios**:

1. **Given** a store on a volume without persistent ACLs and a newer left copy, **When** the
   store is read, **Then** the copy's content is the store.
2. **Given** a left copy the account cannot decrypt, **When** two writes happen, **Then** the
   copy still exists.
3. **Given** a lock file nobody holds but this account cannot open, **When** the store is used,
   **Then** the use fails at once with a reason, not after 10 s of waiting.

---

### User Story 3 - The sign-in channel admits only the plug-in and its own Git runs (Priority: P1)

The private pipe between the plug-in and its askpass must not let another program learn the
token, a password or forge an answer, and must not let a sandboxed program exhaust the
plug-in's threads. After the fix a process at a lower integrity level can neither connect nor
add an instance, the askpass verifies the server before it sends anything secret, a client that
stalls is dropped in bounded time, and a failed instance does not leave the channel silently
dead.

**Why this priority**: severity 6 (R1-2) and 4 (R1-1), reproduced.

**Independent Test**: the channel harness: a Low-integrity client cannot open the pipe; a
squatter instance cannot obtain the token; 1000 stalled connections leave no worker after stop.

**Acceptance Scenarios**:

1. **Given** a squatter instance of the pipe name, **When** the askpass connects to it,
   **Then** the askpass sends no token and accepts no answer from it.
2. **Given** a client that never reads, **When** the server answers and stops, **Then** no
   worker thread remains.
3. **Given** the next pipe instance cannot be created once, **When** the next Git run asks,
   **Then** the channel still works or the run is told that it cannot ask.

---

### User Story 4 - Sign In, Enter, Replace and Remove act on the password Git really uses (Priority: P2)

The *Sign In...* dialog and the store must address the same credential Git asks for: a remote
with an explicit port (`:443`), a percent-encoded user (`user%40corp.com`), an upper-case host,
a path-scoped helper (`[credential "https://dev.azure.com/org"]`), a scheme-less helper pattern,
`useHttpPath` decided by Git's rule, `insteadOf` rewrites. After the fix what the dialog shows,
stores and removes is what Git asks for, and *Use Git Credential Manager* leaves no other helper
answering first while claiming the change is complete.

**Why this priority**: severity 3-4 each, many reproduced; a password the user removed that is
still used is a security surprise.

**Independent Test**: harness rows built from Git 2.51.1's real requests and prompts; Git
fixture rows with marker helpers.

**Acceptance Scenarios**:

1. **Given** a remote `https://User%40Corp.com@host/x`, **When** the user removes the password,
   **Then** Git no longer finds it.
2. **Given** only a path-scoped helper, **When** the user enters a password, **Then** that
   helper stores it.
3. **Given** an included or URL-scoped helper, **When** the user chooses Git Credential
   Manager, **Then** the confirmation names every helper that would still answer first, and no
   such helper is left answering afterwards without the user being told.

---

### User Story 5 - The Git window never freezes on a helper and questions cannot be lost (Priority: P2)

The *Sign In...* dialog and the *Passwords* page run Git (and through it every credential
helper) on the window thread with no cancel and no time limit; a question can be hidden behind
another window or held by a nested dialog; closing the window during a clone or cancelling a
clone's question leaves a half-made folder. After the fix such Git calls keep the window
responsive and end after a time limit, a question is modal for the whole Git window, and a
clone that is cancelled or closed is cleaned up or asks first.

**Independent Test**: probe rows with a slow helper (window answers `WM_NULL` within 1 s),
a clone cancelled at its question (folder removed), a close during a clone (question shown).

---

### User Story 6 - Secrets do not linger or show (Priority: P3)

Typed passwords, the output of `git credential fill`, records removed from the store and the
pipe token must not stay in freed memory; a credential helper written inline with a literal
password and a token used as an address's user name must not appear in visible text. After the
fix the claims of `PRIVACY.md` and the 457 contracts about secrets in memory and in text are
true.

**Independent Test**: heap harness rows (0 freed blocks holding the marker secret) and a
cross-process memory scan probe of the running program after a sign-in.

### Edge Cases

- A question that comes for a host that is not a remote of the repository: no *Remember* box
  is offered, nothing is stored.
- A server that answers 403 to the stored password: the background fetch does not send it again
  and again.
- A refused entry whose exact password later succeeds is no longer refused.
- A store bigger than the read limit is never written.
- A FIDO notification (`SSH_ASKPASS_PROMPT=none / confirm`) does not leave an answer dialog open
  after ssh ended it.
- Program close or plug-in unload while questions are queued: no leaked request, no code run in
  an unloaded module.

## Requirements *(mandatory)*

Every requirement names the finding ids it fixes; every id of `evidence/FINDINGS.md` is named
by exactly one requirement or recorded under *Not changed* with the reason.

### Functional Requirements

**SSH and askpass (R5, R8)**

- **FR-001** (R5-1, R8-3): every run that is not a pure read and has no sign-in session gets
  ssh batch mode unless the user chose the ssh command; the decision is a pure rule with
  saltests ("may reach a remote" is true for every non-read run); it adds at most one short
  Git process to a run (measured on stage and commit).
- **FR-002** (R5-2, R5-3, R8-4): a question from ssh (password, passphrase, host key, other) that
  is refused, cancelled, abandoned or cannot be shown ends the asking ssh before the answer
  "no" is returned; a run whose session could not be attached runs ssh in batch mode - or, when
  the user chose the ssh command (never put in batch mode), is not started and says why (review
  round 4, V3-1; contract C1.3 / C1.4).
- **FR-003** (R8-2): a cancelled question never kills a write step's Git: for a write run only
  the asking ssh process ends (verified to be in the run's job); an https question in a write
  run answers "no" and Git fails cleanly; network runs keep ending their job.
- **FR-004** (R5-4): `SSH_ASKPASS_PROMPT=none` shows no answer field and needs no answer;
  `confirm` asks yes / no; a question whose askpass client disconnected is withdrawn.
- **FR-005** (R5-5): the "not a remote" warning compares SSH hosts with ports normalised
  (`[host]:port`), and is not shown where the prompt's host cannot be compared (an ssh alias).
- **FR-006** (R5-6): the merge-tool run carries no forced askpass, no plug-in `SSH_ASKPASS`,
  no `GIT_TERMINAL_PROMPT=0` and no `LC_ALL=C` into the tool.
- **FR-007** (R8-5): the clone's `core.askPass` query reads includes as Git does.
- **FR-008** (R4-4): every run of an untrusted repository carries `-c credential.helper=` and,
  without a session, the plug-in's own askpass that answers nothing; an inherited user askpass
  is not used for an untrusted repository.

**The channel (R1, R7-3)**

- **FR-010** (R1-1, R1-2): the pipe carries a mandatory integrity label at the server's own
  level that forbids lower levels to write, read or create instances; a client is dropped when
  it stalls (bounded wait instead of an unbounded flush).
- **FR-011** (R1-2): the label of FR-010 is on every instance, so a process at a lower
  integrity level (also a normal process against an elevated program) cannot add an instance;
  the 457 F2 claim (the server check identifies the instance) is corrected - it identifies the
  pipe name's creator; same-level squatting is outside the threat model.
- **FR-012** (R1-3): a failed next instance is retried; a dead accept thread is detected and the
  server restarted, or the channel reported unavailable.
- **FR-013** (R1-4, R7-3): the environment block with the token is wiped after the process
  starts; a sign-in message posted to a window being destroyed is never leaked (posted under
  the session lock, queued messages drained and freed at destroy).

**The store and the Passwords page (R2, R6-3..5)**

- **FR-020** (R2-1): on a volume without persistent ACLs every left copy counts as this
  account's (DPAPI decides); recovery works there.
- **FR-021** (R2-3): only a copy that was read successfully is ever deleted.
- **FR-022** (R2-2): the portable edition keeps one store per account and computer; the older
  account-only store is adopted once when it decrypts on this computer, and never moved, renamed
  or deleted when it does not.
- **FR-023** (R2-4): an access-denied lock file that no process holds fails at once with a
  reason.
- **FR-024** (R2-5): a *Remember* or a refused mark that cannot be stored is reported to the
  user (run result / band), never dropped silently.
- **FR-025** (R2-6): the *Passwords* page shows an entry's path (read-only); a changed entry
  keeps its creation time, unknown keys and refused mark unless a new password was typed.
- **FR-026** (R2-7): a store above the read limit is never written.
- **FR-027** (R2-8): `ReplaceFile`'s left temporary files are removed; an update reported as
  failed did not land.
- **FR-028** (R6-3, R6-4, R6-5): removed records, lookup keys and *Start a New Store* leave no
  secret in freed memory.

**Which password goes where (R3, R4)**

- **FR-030** (R3-1): an address's port is kept as Git keeps it; the default port compares equal
  to no port wherever two addresses are compared.
- **FR-031** (R3-2, R4-2, R3-6, R4-10): user name, host and path are percent-decoded as Git
  decodes them wherever the plug-in builds a request or a store key; a decoded control
  character refuses the address; prompt matching keeps working with both forms.
- **FR-032** (R3-3): prompt matching compares scheme and host case-insensitively.
- **FR-033** (R3-4): after a background run fails because the server refused the stored
  password, the background fetch of that tab stops until a foreground network run or a sign-in
  succeeds.
- **FR-034** (R3-7): the "stored password was refused" warning finds path entries.
- **FR-035** (R3-8): no *Remember* box and no store line for a host that is not a remote.
- **FR-036** (R3-9): a refused entry whose exact password succeeds is no longer refused.
- **FR-037** (R4-1): the dialog's `fill / approve / reject` always carry the decoded path; Git
  applies `useHttpPath`.
- **FR-038** (R4-5, R4-6): the helper list and the `useHttpPath` value follow Git's rules
  (scheme-less patterns, user-scoped patterns, every matching entry in order, last wins).
- **FR-039** (R4-3, R4-8): *Use Git Credential Manager* finds helpers through includes and URL
  scopes, names every one that would still answer first, and changes the files so that a failed
  step never leaves the user with no helper.
- **FR-040** (R4-7): the confirmation names the file Git really writes (Git's home rule, a
  linked worktree's common configuration).
- **FR-041** (R4-9): the dialog shows remotes with `insteadOf` applied and push addresses.

**Windows and threads (R7, R8)**

- **FR-050** (R7-1): Git calls of the *Sign In...* dialog and the *Passwords* page keep the
  window responsive (never block the window thread; never pump Tandem Commander's main thread);
  non-interactive calls end after 30 s (Passwords page reads: 10 s) with a message that Git or
  its helper did not answer; `approve` / `reject` end on the dialog's Cancel.
- **FR-051** (R7-2): a sign-in question disables every other window of the Git window's thread
  while it is shown.
- **FR-052** (R7-4, R8-1): closing the Git window during a clone asks first; a clone ended by a
  cancelled question removes the folder it created.
- **FR-053** (R8-6): the *Sign In* button of the progress window follows a resize.
- **FR-054** (R8-8 a): the allowed-host set of a session is computed once, also when two
  requests arrive together.

**Secrets (R6)**

- **FR-060** (R6-1, R6-2): conversions of secret text and the output buffer of a secret run are
  wiped before they are freed; reading a form never copies the secret field unless asked.
- **FR-061** (R6-6): a credential helper written inline (`!...`) is shown by a fixed text; the
  command log of the helper query shows a placeholder.
- **FR-062** (R6-7): remote addresses in lists are shown with their whole user-info redacted.

**Documents**

- **FR-070** (R2-9, R1-2, R8-7, R2-2): the 457 contracts / research claims and `PRIVACY.md`
  are corrected where they are untrue (entropy encoding, description, lock design, F2, pipe
  inheritance comment, the per-computer portable store), in place with a "Corrected by feature
  458" note.

### Not changed (recorded, not a defect)

- **R3-5**: Git's own behaviour (it erases the credential it filled); the plug-in's refused mark
  is gentler than Git's helpers' delete and heals through FR-036.
- **R6-8**: a literal `/` in an address's password is not a password for Git either; no change.
- **R8-7**: the handle list already isolates the plug-in's runs; the microseconds in which a
  child pipe end is inheritable matter only against a process the core starts at that instant
  with every handle inherited; the overstated 455 comment is corrected.
- **R8-8 (b)**: a session costs nothing until a request comes.
- **R6-7, the "Stored for" user name**: the account the user must see to recognise the entry.

### Key Entities

- **Store record**: protocol, host (with port as written), path, user, secret, created,
  last used, refused, unknown keys.
- **Sign-in session**: the run's token, job, allowed hosts, pending *Remember*, questions.
- **Question**: kind (password, passphrase, host key, FIDO notice / confirm, other), host, user,
  owner window, state (shown, answered, abandoned, withdrawn).

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: 0 empty SSH password attempts in every scenario of User Story 1 (78 before).
- **SC-002**: every finding id has a test or probe row that fails on the plug-in before and
  passes after, or a recorded reason under *Not changed* / *NOT DRIVEN*.
- **SC-003**: the store harness keeps the newest readable content in 100 % of its scenarios.
- **SC-004**: no stalled or hostile client keeps a server thread after stop; a lower-integrity
  process cannot open the pipe.
- **SC-005**: the Git window answers within 1 s while a helper hangs; the hang ends within the
  time limit.
- **SC-006**: saltests 0 failed; encoding guard TOTAL 0; build succeeds; probes 457 `signin.ps1`
  and `rm_askpass.ps1` still pass.
- **SC-007**: a refute-first review round finds nothing left to fix.

## Assumptions

- Same-user malware at the same integrity level is outside the threat model (457), except where
  a cheap protocol step closes a gap the documents claimed closed.
- OpenSSH's `read_passphrase` behaviour (an askpass that fails gives an empty string) holds for
  Git for Windows' OpenSSH 10.2 and Windows OpenSSH 9.5 (measured).
- Real FAT sticks, FIDO keys, an elevated program and two computers sharing a portable store
  are person checks (release checklist); harness substitutes are used in the run.
