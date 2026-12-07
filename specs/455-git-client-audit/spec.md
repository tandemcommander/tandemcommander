# Feature Specification: Git Client stabilization — the findings of the seven-reviewer audit

**Feature Branch**: `455-git-client-audit`
**Created**: 2026-12-07
**Status**: Draft — autonomous run of `/tandem-backlog-implement`
**Input**: Backlog item `git-client-audit-stabilization` (`backlog/items/git-client-audit-stabilization/desc.md`) — "Git Client audit: security holes, data loss, hangs and wrong-tab actions". The maintainer (2026-12-07) had the Git Client plug-in (features 449, 451, 452) reviewed by seven independent reviewers and asked for every defect they found to be fixed and proven fixed by tests — stabilization, no new functionality. From backlog item git-client-audit-stabilization.

## How to read this specification

- **What it is.** Forty-eight defects of the Git Client plug-in, grouped by what they do to the
  user. Each has an id used everywhere in this feature (fix-log, tests, probe rows, review):
  **S** security, **D** the user's data, **T** acting on the wrong tab or files, **P** hangs,
  crashes and lifetime, **O** reading Git's output, **G** Git operations, **H** integration
  with the main window and the system. The number in parentheses is the reviewers' severity
  (1-10).
- **Source of truth.** The item's *Problem* lists every finding; the seven reports in the
  item's `evidence/` folder (copied to `specs/455-git-client-audit/evidence/` at closing) give
  `file:line` at `1bc9bf6e`, the reproduction and the proposed fix of each. This specification
  says what the finished plug-in does; it does not repeat the reproductions.
- **Measured at `e71249a0`** (code identical to `1bc9bf6e`): S1, S2, D1, D5 and G2 replayed
  with the plug-in's exact Git argument lists (Git 2.51.1) — the submodule's fsmonitor program
  and an `ext::` remote's program ran, the uncommitted work of a submodule was lost, a merge in
  progress was dropped by *Unstage All*, a dialog pull pulled a tag of the branch's name. O1
  and T1 confirmed by code. Baseline: `build.cmd` BUILD SUCCEEDED, saltests 329,229 checks,
  0 failed.

## Clarifications

### Maintainer decisions

- Fix every finding listed in *Problem* inside this one feature, whatever its severity; it is
  one stabilization item, not to be split and not moved to Inbox - the maintainer asked for
  the plug-in to be stabilized as a whole (2026-12-07) - binding
- Stabilization only: no new functionality, no new commands or options beyond what a fix
  needs (a refusal message, a safer default) (2026-12-07) - binding
- Every fixed finding gets a test that fails before the fix and passes after (saltests for
  pure rules, a Git fixture replay, or a probe row) - the maintainer wants the defects proven
  fixed, not only reviewed (2026-12-07) - binding

### Session 2026-12-07 (autonomous run)

- Q: A repository whose configuration now yields a finding it did not yield before (a
  `protocol.*` key, a URL-scoped credential helper, a hook whose content changed) — what
  happens to a trust answer the user gave earlier? → A: The finding set changes, so its hash
  changes and the user is asked once more; nothing runs before the answer. (autonomous run:
  conservative — the trust rule of 449 keys the answer on the finding set)
- Q: S2 — must `protocol.ext.allow=never` be forced for every command, also of a repository
  the user trusted? → A: No. It is forced for every read and for every command of a repository
  that is not trusted; a repository's `protocol.*` keys become findings, so a repository that
  sets them is either asked about (and runs nothing until trusted) or the user trusted it
  knowingly. The user's own global configuration is the user's choice and stays in force.
  (autonomous run: conservative — keeps a trusted repository working exactly as Git does)
- Q: S5 — a `https://token@host/...` address: refuse it in the clone and remote dialogs, or
  only hide it? → A: Only hide it: every user-info part of an http(s) address is redacted in
  the command log, the progress window and every message; the address itself still works
  (Bitbucket and others put a user name there). (autonomous run: conservative — no working
  setup is refused)
- Q: D4 — with *Context lines* = 0, refuse hunk and line operations, or build the patch from a
  diff with context? → A: Refuse them with a message that names the option (the diff stays
  visible with 0 lines of context); whole-file operations are unaffected. (autonomous run:
  conservative — refuses rather than guesses where Git puts a context-less hunk)
- Q: D1 / D2 — what do Discard and Remove do with a submodule? → A: Submodule entries are left
  out of both and the user is told which were left out; Discard of other files in the same
  selection still runs. Every `restore` / `checkout` step passes `--no-recurse-submodules`.
  (autonomous run: conservative — nothing inside a submodule is ever thrown away by the
  parent's commands)
- Q: P1 — a merge tool without a window (`vimdiff`, `nvimdiff`, `emerge`, ...)? → A: Resolve
  with a merge tool refuses a configured tool known to run in a terminal, naming it; the merge
  tool step can be cancelled (the tool writes the file only when it saves).
  (autonomous run: conservative + item Approach)
- Q: O2 — what does the commit graph draw in a filtered history (author / message filter)? →
  A: Each row's own dot only — no lines, since the rows between are hidden; in the first-parent
  view the lines follow first parents only. The number of lanes is capped so it can never wrap.
  (autonomous run: conservative)
- Q: G7 — *Delete remote branch* with a fetch refspec other than the default? → A: The remote
  branch is found through the remote's own fetch refspecs; when no refspec maps it back
  unambiguously the deletion is refused with a message. (autonomous run: conservative —
  refuses rather than deletes another branch)
- Q: T1 — when the follow-up of a job of tab A comes while tab B is active, where does the
  user see it? → A: The Git window activates tab A first (as the diff window's line actions do
  since 449), then shows the follow-up's question or runs its job there; a follow-up whose tab
  is gone does nothing. (autonomous run: conservative — the user sees which repository the
  question is about; no new texts)
- Q: P4 — does a commit message typed but not committed keep the window from closing
  unattended? → A: No: the window writes every tab's draft to disk when it closes (feature 449,
  `GcSaveDraft` on `WM_DESTROY` / tab close), so nothing is lost; only a write, a clone, a
  network operation or a background fetch in progress withdraws the declaration.
  (autonomous run: rule — the API contract: "a window with unsaved input ... MUST NOT be
  declared"; the input is saved)
- Q: P6 — how long does closing wait for a background fetch? → A: As long as the plug-in
  already waits for its workers when closing (up to 10 s); a fetch still running after that is
  ended as before (the rare case of a server that does not answer). (autonomous run:
  conservative — a close never hangs)
- Q: The PRIVACY.md sentence about which actions use the network (R1 F7) → A: Not part of this
  feature (a public claim, maintainer-owned): decision item `git-client-privacy-network-actions`.
  Nothing in this feature adds network communication. (autonomous run: rule — stop-rules §1)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - An untrusted repository runs none of its programs (Priority: P1)

A user opens a repository they downloaded or got from someone else. Whatever its configuration
says — in the repository itself, in one of its submodules (wherever the submodule's Git folder
lives), through an include, a URL rewrite or a transport setting — no program of the
repository runs before the user trusts it: not when it opens, not on refresh, fetch, pull,
push, commit or LFS fetch.

**Why this priority**: S1 and S2 (severity 9) let a copied repository run code on the user's
machine despite the promise of feature 449.

**Independent Test**: fixture repositories whose configuration points at a marker program
(submodule fsmonitor, submodule clean filter, `protocol.ext.allow` + `ext::` remote,
`credential.<url>.helper`, `core.alternateRefsCommand`, `gpg.ssh.defaultKeyCommand`,
`lfs.customtransfer.*.path`, a lazy fetch through `protocol.<x>.allow`): open each in the Git
Client, refresh, fetch, commit → no marker file appears; each repository is reported as having
findings (the trust question lists them).

**Acceptance Scenarios**:

1. **Given** a repository with an embedded submodule whose own `.git` sets `core.fsmonitor`,
   **When** the user opens the parent, **Then** the trust question lists the submodule's key
   and, before any answer and after *Open Safely*, the program never runs.
2. **Given** a repository with `protocol.ext.allow=always` and an `ext::` remote, **When** the
   user fetches (after *Open Safely*), **Then** the fetch fails with Git's message and the
   program never runs.
3. **Given** the trust scan meets a reparse point, more submodule configurations than it reads,
   or a nesting deeper than it follows, **Then** it reports a finding (the repository is not
   treated as clean).

### User Story 2 - Nothing the user made is thrown away silently (Priority: P1)

Discard, Remove, Reset Hard, Unstage All, hunk / line operations and Undo either keep the
user's work (a snapshot, the Recycle Bin, Git's own operation state) or refuse with a message
— never lose it without saying so.

**Why this priority**: D1-D5 (severity 6-7) lose uncommitted work or a merge in progress.

**Independent Test**: fixtures for each case (submodule with local changes and
`submodule.recurse=true`; untracked folder where the reset target has a file and the reverse;
a merge with conflicts; a sparse checkout; an intent-to-add file; a staged rename; a conflicted
index) → after the operation the work is present, in the snapshot, in the Recycle Bin, or the
operation was refused with a message.

**Acceptance Scenarios**:

1. **Given** a modified submodule, **When** the user discards or removes it, **Then** the
   submodule is left out with a message and its files are unchanged.
2. **Given** untracked files or folders in the way of a Reset Hard target, **When** the user
   resets, **Then** the question lists them and a snapshot holds them before they go.
3. **Given** a merge in progress, **When** the user clicks *Unstage All*, **Then** the merge
   stays in progress (*Continue* / *Abort* still offered).
4. **Given** *Context lines* = 0, **When** the user stages, unstages or discards a hunk or
   lines, **Then** the action is refused with a message naming the option.
5. **Given** an index operation whose index state before or after could not be recorded, **When**
   the user chooses Undo, **Then** Undo refuses instead of reporting success or overwriting
   later staging; Undo in a sparse checkout keeps the skip-worktree entries.

### User Story 3 - Every action acts on the repository and files the user chose (Priority: P1)

A follow-up of a finished operation (the diverged-pull question, a push rejection's Pull /
Force Push, a forced branch delete, push after commit) acts on the tab that ran the operation,
even when the user switched tabs meanwhile; diff windows do nothing while the Git window asks a
question; the File Status selection follows the files, not row numbers.

**Why this priority**: T1 (severity 8) force-pushed another repository's branch over a remote.

**Independent Test**: two tabs of clones of one remote; run a push that is rejected in tab A,
switch to tab B, answer *Force Push* → tab A's branch is pushed, tab B and its branch are
untouched; selection rows: select a file, create a file that sorts above it, wait for the
refresh → the same file is still selected.

**Acceptance Scenarios**:

1. **Given** a job of tab A ends while tab B is active, **When** its follow-up runs, **Then** it
   runs in tab A (or is dropped with a message when tab A is gone).
2. **Given** the Git window shows a question, **When** the user acts in a diff window, **Then**
   the diff window refuses until the question is answered.
3. **Given** a selection in the File Status lists, **When** the lists are rebuilt (refresh) or
   another tab is activated, **Then** the selection is kept by path (or cleared), never moved to
   other files.

### User Story 4 - No operation hangs or crashes the program (Priority: P2)

A terminal merge tool, a hook that leaves a background process holding Git's output, a forced
unload during a write, a running background fetch at exit, or an idle Git window during an
installer update never hang Tandem Commander, crash it, kill Git mid-write, or block the update.

**Why this priority**: P1-P4 (severity 6) hang the window for ever, crash the process or block
every update.

**Independent Test**: fixture with a `post-commit` hook that backgrounds a sleeping process →
commit ends within a few seconds of Git's exit; `merge.tool=vimdiff` → refused at once; the
unattended-close decision of feature 118 with an idle Git window → agrees, with a write running
→ declines.

**Acceptance Scenarios**:

1. **Given** Git exited while a process it started still holds the output pipe, **When** the
   run is waited for, **Then** the run returns within about 2 seconds of Git's exit.
2. **Given** an idle Git window, **When** an installer asks the program to close unattended,
   **Then** the Git window does not decline it; **Given** a write, a clone, a background fetch
   or an unsaved commit draft, **Then** it declines.
3. **Given** a forced unload while a write runs, **Then** the plug-in ends its Git processes and
   workers before it reports that it may be unloaded.

### User Story 5 - Git's own messages and data are read correctly (Priority: P2)

Failures show Git's own `fatal:` / `error:` text; the history shows every commit with its text
decoded correctly whatever the user's encoding settings and whatever bytes a name or subject
holds; the graph stays small in filtered views; a conflicted file's diff shows its content.

**Why this priority**: O1 and O2 (severity 7) hide every error message and freeze large views.

**Independent Test**: saltests on the pure message filter, the log splitter with control bytes
in fields, the graph with 10,000 first-parent merges; fixtures with `i18n.*Encoding=cp1250`
and `diff.srcPrefix`.

**Acceptance Scenarios**:

1. **Given** a failed Git command, **Then** the message shows its `fatal:` / `error:` /
   `hint:` / `CONFLICT` lines and drops only progress lines.
2. **Given** a history filtered by author or shown first-parent, **Then** the graph has at most
   a small, bounded number of lanes.
3. **Given** an author name or subject with an RS byte, **Then** the commit is listed whole.

### User Story 6 - Git operations do what Git would do (Priority: P2)

Pull, push, cherry-pick, tag, commit of a concluded merge, deleting a remote branch, tracking a
remote branch, checkout of a typed commit, rebase and stash do exactly what the same Git command
does, or say why they did nothing.

**Why this priority**: G1-G4 (severity 4-5) leave state pending or act on the wrong ref.

**Independent Test**: fixture replays per finding (sequencer queue, branch + tag of one name,
local upstream, `pushRemote`, `# Conflicts` message, `#` tag lines, custom refspec, ambiguous
short name).

**Acceptance Scenarios**:

1. **Given** a multi-commit cherry-pick that stopped on a conflict, **When** the user resolves
   and commits, **Then** the remaining picks are applied (or *Continue* / *Abort* stay offered).
2. **Given** a remote with a tag and a branch of one name, **When** the user pulls that branch
   from the dialog, **Then** the branch is pulled.

### User Story 7 - The main window and the system see what the Git Client did (Priority: P3)

Panels on mapped drives, SUBST drives and junctions refresh after a Git write; opening from
inside `.git` of an untrusted-owner repository asks once; temporary copies never collide; the
recent list holds one entry per path.

**Independent Test**: probe rows with a SUBST drive; saltests on the pure naming and list rules.

### Edge Cases

- A submodule without a checked-out work tree (not initialized): nothing to scan, nothing runs.
- A submodule whose `.git` file points outside the parent: its real Git folder is scanned.
- A repository with 300 submodules: the scan reports the cap as a finding (Open Safely).
- Undo after an operation that ran while another Git process held `index.lock`: refused.
- A follow-up whose tab was closed meanwhile: nothing runs (a tab with a running job cannot be
  closed, so only the question's own modal loop could let it go; the stash stays in the list,
  as for any stash).
- A diff larger than the in-memory limit: the "too large" notice, without reading it whole.
- Git older than the security releases of 2024-05 (no `GIT_NO_LAZY_FETCH`): reads still never
  fetch, because every transport is forbidden for reads explicitly.

## Requirements *(mandatory)*

### Functional Requirements

**Security**

- **FR-S1**: The trust scan MUST read the configuration of every submodule Git would enter —
  each gitlink of the index, resolved to its real Git folder (an embedded `.git` folder, a
  `.git` file pointing anywhere, `.git/modules`) — and MUST report a reparse point, a cap of
  files or depth reached, or a gitlink it cannot resolve as a finding (fail closed). For a
  repository that is not trusted, status and diff reads MUST NOT enter submodules
  (`--ignore-submodules=dirty`), and the neutralizing values MUST cover the submodules'
  findings.
- **FR-S2**: These keys MUST be findings: any `protocol.*` key, `credential.<url>.helper`,
  `core.alternateRefsCommand`, `gpg.<format>.defaultKeyCommand`, `lfs.customtransfer.*.path`,
  `lfs.extension.*.clean|smudge`, `submodule.*.update` starting with `!`, `trailer.*.command` /
  `.cmd`, and a `remote.*.url` / `pushurl` or `url.*.insteadOf` naming the `ext::` transport.
  For a repository that is not trusted, `protocol.ext.allow=never` MUST be passed and each such
  finding neutralized.
- **FR-S3**: Every read MUST forbid every transport explicitly (`protocol.<name>.allow=never`
  for file, ext, git, ssh, http, https and every protocol key the scan found) in addition to
  `protocol.allow=never`.
- **FR-S4**: A hook finding MUST carry the hook file's size and last-write time, and the
  `core.hooksPath` folder's hook files MUST be listed too, so a changed hook asks again.
- **FR-S5**: The user-info part of an http(s) address (also without a password) MUST be
  redacted wherever the plug-in shows or logs a command or message.
- **FR-S6**: `git lfs track` MUST NOT read a file name as an option; `branch
  --set-upstream-to` MUST pass the full remote ref and end options; Git LFS detection MUST run
  outside any repository; the pipe handles MUST be inheritable only around the start of the
  child process.

**User data**

- **FR-D1**: Discard MUST leave submodule entries out (with a message naming them) and every
  `restore` step MUST pass `--no-recurse-submodules`.
- **FR-D2**: Remove MUST refuse submodule entries with a message.
- **FR-D3**: The files a Reset Hard (and an abort that resets) throws away MUST include
  untracked files inside a path the target has as a file and untracked files at a path the
  target has as a folder; they MUST be listed in the question and kept in the snapshot.
- **FR-D4**: Hunk and line Stage, Unstage and Discard MUST be refused with a message while
  *Context lines* is 0.
- **FR-D5**: *Unstage All* MUST unstage without ending a merge, cherry-pick or revert in
  progress.
- **FR-D6**: Undo of an index operation MUST restore only the paths the operation changed and
  MUST keep skip-worktree and intent-to-add entries it did not touch.
- **FR-D7**: Discard of an intent-to-add file MUST treat it as a new file (Recycle Bin and
  removal from the index), never write an empty file over it.
- **FR-D8**: Partial operations on a renamed or copied file's diff MUST be refused with a
  message.
- **FR-D9**: Undo of an index operation MUST refuse when the index before or after the
  operation was not recorded and the undo is nothing but its index part (stage, unstage, stop
  tracking); an undo that also brings files back from its snapshot (discard, remove, resolve,
  reset) runs without its index part - never a `read-tree` over an index nobody checked
  (amended after review round 1, M2: `write-tree` always fails on an unmerged index, so the first
  form removed Undo of every resolve).
- **FR-D10**: Undo of a checkout MUST name the old branch as a branch only (never a path).

**Wrong target**

- **FR-T1**: Every job MUST run in the tab it was made for; a follow-up MUST target its tab by
  id, activate that tab before it asks or runs anything, and MUST do nothing when that tab is
  gone. While another question, box or wait of the window is open, a follow-up and a newly
  opened repository wait until it ends (`WhenNoModal`), so the tab never changes under a command
  that waits in its question (amended after review rounds 1 and 2).
- **FR-T2**: Diff windows MUST refuse stage / unstage / discard actions while any Git Client
  modal question, menu or dialog of the same thread is open; a command that asked a question
  MUST act on the repository it asked about.
- **FR-T3**: The File Status selection MUST be restored by path after a rebuild and cleared
  when another tab is activated.

**Hangs, crashes, lifetime**

- **FR-P1**: Resolve with a merge tool MUST refuse a configured tool known to run in a terminal
  and MUST be cancellable.
- **FR-P2**: A run MUST return within about 2 seconds after Git exits even when a child of Git
  still holds its output pipes.
- **FR-P3**: A forced release MUST end the plug-in's Git processes and wait for its workers
  before it allows the unload.
- **FR-P4**: The Git window and its diff windows MUST declare themselves closable unattended
  while nothing would be lost (no write, clone or background fetch runs; drafts are saved when
  the window closes) and withdraw that otherwise; a running read MUST NOT refuse an unattended
  close.
- **FR-P5**: A command that ended normally MUST NOT kill the processes it left running.
- **FR-P6**: Closing or unloading MUST NOT kill a running background fetch at once; it waits
  for it as long as for the other workers (up to 10 s).
- **FR-P7**: Git runs that can take long MUST NOT run on the Git window's thread (the autostash
  check, `--contains`, `rev-list --count`, `config --list`, the ownership dialog's discovery and
  its `safe.directory` write).
- **FR-P8**: A diff MUST be read with a limit and shown as too large when it passes it.
- **FR-P9**: Git detection MUST NOT change the git path other workers use; shell calls MUST be
  inside the modal scope (rule 143); a superseded history load MUST be cancelled; the stderr line
  buffer MUST be bounded; menu texts MUST be cut at whole characters; a `gitdir` file MUST be
  read whole.

**Git output**

- **FR-O1**: The message of a failed command MUST keep every line that is not progress.
- **FR-O2**: The commit graph MUST follow first parents only in the first-parent view, draw no
  lines in a filtered view, and cap its lanes.
- **FR-O3**: Every command MUST write and read commit text as UTF-8 whatever the user's
  `i18n.commitEncoding` / `i18n.logOutputEncoding`.
- **FR-O4**: The diff of a conflicted file MUST show its combined diff (read only).
- **FR-O5**: History and stash records MUST be split so that no byte of a name or message can
  end or drop a record.
- **FR-O6**: Diff headers MUST use the `a/` `b/` prefixes whatever the user's `diff.srcPrefix`
  / `diff.dstPrefix`.

**Operations**

- **FR-G1**: A cherry-pick / revert queue Git keeps (`sequencer/todo`) MUST count as an
  operation in progress, and Commit during it MUST continue the queue.
- **FR-G2**: A pull from the dialog MUST name the branch unambiguously (plain pull for the
  upstream, `refs/heads/<name>` otherwise).
- **FR-G3**: Pull of a branch whose upstream is a local branch MUST run as Git's plain pull.
- **FR-G4**: The Push dialog's defaults MUST be where Git would push.
- **FR-G5**: Committing a concluded merge or cherry-pick without a message MUST strip Git's
  comment lines.
- **FR-G6**: An annotated tag's message MUST keep lines starting with `#`.
- **FR-G7**: *Delete remote branch* MUST map the remote-tracking branch back through the
  remote's fetch refspecs and refuse when it cannot.
- **FR-G8**: Checkout of a typed commit MUST detach (after the existing question) or say why
  not; Rebase MUST NOT be offered on a detached HEAD; Stash with nothing to stash MUST say so;
  the two-step pull MUST show Git's reason when the upstream is gone.

**Integration**

- **FR-H1**: After a Git write the panel refresh MUST be posted for the folder spelling the tab
  was opened from as well as Git's top level; *Show in Panel* MUST prefer that spelling.
- **FR-H2**: Answering the ownership question for a folder inside the Git folder MUST open the
  repository's top level, and *Trust* MUST NOT add a `safe.directory` entry that exists already.
- **FR-H3**: Temporary copies for View / Compare MUST be unique per request.
- **FR-H4**: The focused-folder fallback MUST compare folder identities.
- **FR-H5**: The recent list MUST hold one entry per path (`SalPathEqualOrdinalCI`) and
  de-duplicate when loaded.
- **FR-H6**: The diff window's title MUST be set with `SplSetWindowTitleW`.

**Tests** (maintainer decision 3)

- **FR-X1**: Every finding MUST have a test that fails at `e71249a0` and passes after: a
  saltests check for each pure rule, a probe row (hidden desktop, the plug-in itself) for
  behaviour of the plug-in, or both. The probes of 449 (I1-I4), 451, 452 and `inventory.py`
  MUST stay green.

### Key Entities

- **Finding**: a configuration key / hook that makes Git run a program; the trust answer is
  kept for the set of findings (hash).
- **Job**: an operation of one tab (steps, snapshot, journal entry, follow-up).
- **Journal entry**: what Undo needs (refs, index tree before / after, snapshot).

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: 0 of the marker programs of the S1 / S2 / S3 fixtures run when the repositories
  are opened, refreshed, fetched, committed to (before: each one ran).
- **SC-002**: 0 bytes of user work lost in the D1-D10 fixtures (before: D1, D2, D3, D7 lost
  files; D5 lost the merge state).
- **SC-003**: Follow-ups and diff-window actions act on 0 files or repositories the user did not
  choose in the T1-T3 probe rows (before: the other tab was acted on).
- **SC-004**: A commit with a backgrounded hook returns within 3 s of Git's exit (before: when
  the background process ended); a terminal merge tool is refused within 1 s (before: never
  ended).
- **SC-005**: A failed command's message shows Git's `fatal:` / `error:` line in 100 % of the
  test inputs (before: 0 %).
- **SC-006**: The graph of 10,000 first-parent merges uses fewer than 10 lanes (before: 10,001).
- **SC-007**: saltests and every existing Git Client probe pass; every new test fails on the
  build before the feature (negative control recorded).

## Assumptions

- Assumption (autonomous run): the reviewers' reproductions (Git 2.51.1) represent Git 2.41+
  behaviour; where a behaviour depends on the version, the fix works on 2.41 (the floor).
- Assumption (autonomous run): GUI-only rows that need a real keyboard, a real terminal merge
  tool window or a network share are recorded NOT DRIVEN and owed to a person.
- Assumption (autonomous run): new and changed messages are translated by the project's
  two-stage `.slt` refresh (stop-rules §2.13).
- Out of scope: the PRIVACY.md wording (decision item `git-client-privacy-network-actions`); new
  commands or options.
