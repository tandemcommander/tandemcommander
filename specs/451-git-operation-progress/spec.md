# Feature Specification: Git Client — a progress window for long-running Git operations

**Feature Branch**: `451-git-operation-progress`
**Created**: 2026-12-04
**Status**: Draft — Q1–Q3 answered by the maintainer (2026-12-04); ready for `/speckit-clarify` or `/speckit-plan`
**Input**: User description: "V git klientovi je potreba pridat dialogove pop-up okno pro asynchronni GIT operace, ktere mohou z principu trvat delsi dobu / typicky push, pull, fetch, commit, atd.. nyni se nic nedeje, napr. pull muze trvat dlouho a uzivatel nema zpetnou vazbu. Cilem je detailni analyza a nasledne implementace pop-up okna, ktere se zobrazi nad klietem a bude detailne informovat o aktualnim stavu, resp. prubehu provadene akivity - pokud je mozne sledovat progress tak urcite sledovat progres, at uzivatel vi, kdy bude operace dokoncena. Zaroven by mel uzivatel mit noznost operaci prerusit - Cancel tlacitko? .. Behem fazi realizace cele nove funkce alokuj nezavisle agenty, ktery budou kontrolova a navrhovat UX a UI desing tak, aby to cele sedelo do konceptu a vizualu Git CLienta."

## How to read this specification

- **What it is.** The Git Client (feature 449) gets a **progress window**: a pop-up shown over
  the Git window while a Git operation runs. It says what runs, in which repository, which
  steps the operation has and which one runs now, what Git is doing at the moment, how far the
  current phase is when Git reports it, and how long the operation has run. It lets the user
  cancel where cancelling is safe, and at the end it shows the outcome with Git's messages, or
  closes.
- **Why.** Today the only feedback is one line at the bottom of the window. It stands still
  whenever Git prints no counters — connecting, signing in, the server preparing data, hooks,
  the merge part of a pull — so a pull "does nothing" for as long as that takes. It drops the
  counts, sizes and speed that Git does report, never says which step runs, and offers
  *Cancel* where the request is silently ignored. Evidence with code references:
  `research/current-state.md`.
- **The research behind it.**
  - `research/current-state.md` (own reading of the code): how operations report progress and
    can be cancelled today, every path that starts one, and the defects.
  - `research/ux-design-proposal.md` (an independent UX/UI designer): interaction model,
    wireframes at 100 % DPI, visual spec, wording, phase names, nine defects D1–D9, five open
    decisions and the screenshot checklist for the review rounds. Where this specification
    settles a decision it cites the proposal as *[UX §n]*.
- **Changes a 449 decision.** 449 chose a non-modal *strip* instead of a dialog (Q024 /
  FR-039) to avoid SourceTree's window-blocking *Process* dialog. The maintainer now asks for
  a pop-up window. This feature keeps what Q024 protected: the window is **modeless**, the Git
  window is never frozen and stays usable, and the strip remains as the window's collapsed
  form.
- **Defects folded in.** The proposal found nine defects in today's feedback and cancelling
  (D1–D9). Two of them are severity ≥ 6:
  - D3: Cancel can kill local write steps of a network job (stash, the merge or rebase inside a
    pull).
  - D4: a cancelled pull leaves the user's changes in a stash without saying so.

  They concern exactly what this feature redesigns, so they are requirements here (FR-016 to
  FR-019) and are not separate backlog items. D1, D2 and D5 to D9 (severity ≤ 5) are fixed
  inside the feature (stop-rules rule 11).
- **Independent design review is part of the feature.** The maintainer asked that independent
  agents check and propose the UX and UI design during the realisation, so that the window fits
  the Git Client's concept and look. The specify phase had one (the proposal); plan,
  implementation and closing have theirs (FR-031).

## Clarifications

### Session 2026-12-04 (the maintainer)

- Q1: Does the window show an estimate of the remaining time? → A: **no estimate.** The window
  shows the step list with the running step, the percentage of the current phase, the counts,
  the amount, the speed and the elapsed time. The step list tells how much of the operation is
  left. (FR-012)
- Q2: Where does a pull's cancel boundary lie? → A: **a pull runs as two steps**, the download
  (a fetch, cancellable) and then the merge or rebase into the branch (a local write, not
  cancellable). The result MUST be the same as one `git pull` for every pull configuration 449
  supports. (FR-017)
- Q3: May the user cancel a commit while its hooks run? → A: **no.** A commit stays
  non-cancellable as 449 decided (Q011 / WF-Q45). *Cancel* is disabled with the reason, and the
  window shows the hook's output and the elapsed time. (FR-018)
- Q: What does the plug-in do when the two-step pull cannot be shown to give the same result
  as one `git pull` for a repository's configuration? → A: **it recognises such configurations
  before the pull and runs one `git pull` for them, not cancellable, and the window says why**;
  every other configuration runs in two steps with a cancellable download. (FR-017)
- Q: What happens to the progress window when the user switches to another repository tab
  during the operation? → A: **the window belongs to its tab**: it hides when another tab
  becomes active (the operation goes on, the tab shows it is busy) and comes back in the state
  the user left it when the tab is active again; a failure on an inactive tab marks the tab
  with an error and opens the error view when the user returns to it. (FR-004, FR-022)
- Q: Does the error view take the keyboard when an operation fails, or appear without moving the
  focus? → A: **it appears without moving the focus**, with the error sound and an announcement
  for screen readers; the keyboard reaches it with F6 or a click. (FR-022, FR-026)
- Q: Does the Git window's taskbar button show the operation's progress, so it is visible while
  the window is minimised? → A: **yes**: the active tab's operation (or a clone) as a green
  bar with the phase's percentage, a moving bar when Git reports no numbers, and a red state
  after a failure until the user acknowledges it. (FR-032)

### Settled without asking (defaults; the maintainer may reopen any)

- Modeless, owned window: never topmost, never takes the focus when it appears, the Git window
  stays usable. [UX §2]
- The window appears only for an operation still running after **1.5 s**. The strip appears
  after 0.4 s. One Options check box turns the window off; failures still show. [UX §2,
  decision 3]
- *Run in Background* is the default button. Esc and the window's close box hide the window;
  they never cancel. The strip's *Details* or *View > Operation Progress* reopens it. Esc in
  the Git window no longer cancels an operation (D9). [UX §2, decision 5]
- Success:
  - Without a message: a "finished" state with a check for 1.5 s, then the window closes.
  - With a message from the server or a hook, or after the user interacted with the window: it
    stays open with the message.

  [UX §2, decision 2]
- A failure always opens the window as the error view, also when the window was hidden or
  never appeared, provided the Git window is in the foreground; otherwise the Git window's
  taskbar button flashes. The view does not take the focus (see the session above). Questions that follow a result (pull diverged, push rejected) come
  after the error view is closed. [UX §2, decision 1]
- A cancel ends without a message box; the window shows "… was cancelled." for 1.5 s and the
  strip carries the note for a few seconds. (D8) [UX §2]
- One progress window per running operation, at most one per repository plus a clone. Each tab
  keeps its own progress, so a tab switch never shows another tab's state (D1, D2). [UX §2]
  Which window is visible after a tab switch: see Q of the session above (FR-004).
- Known Git phase names are shown in the user's language and unknown ones as Git printed them;
  server-side phases are marked "Server:". Lines that are not progress (hints, warnings, errors)
  never become the phase (D6). [UX §6]
- The window's output keeps the last 500 lines, redacted, in memory only. Screen updates are
  coalesced to at most 10 per second (D7). [UX §3]

## User Scenarios & Testing *(mandatory)*

### User Story 1 - See what a long network operation is doing (Priority: P1)

The user pulls (or fetches, pushes, clones) a repository on a slow connection.

- **The window opens** over the Git window after a moment. It names the operation, the
  repository, the branch and the remote, and lists the operation's steps ("Put local changes
  aside", "Get changes from origin", "Merge them into main", "Bring back local changes") with
  the running one marked.
- **The current phase is described in words**: "Contacting origin…", "Downloading objects",
  "Server: Counting objects".
- **When Git reports numbers**, a bar fills and the window shows the counts ("450 of 1,000"),
  the amount transferred and the speed.
- **When Git reports nothing**, the bar shows activity without a percentage and the elapsed
  time keeps counting, so the user always sees that the operation is alive and how far through
  its steps it is.

**Why this priority**: This is the defect the maintainer reported — a pull that gives no
feedback. Without it nothing else in the feature matters.

**Independent Test**: Pull from a fixture remote, slowed down, with enough objects for a
transfer of tens of seconds and local changes to put aside; observe the window from start to
end.

**Acceptance Scenarios**:

1. **Given** a pull still running after 1.5 s, **When** the user started it, **Then** the
   progress window is visible at 1.5 s (± 0.2 s), centred on the Git window, names *Pull*, the
   repository, the branch and the remote, and the keyboard focus stays where the user left it.
2. **Given** the window is open, **When** Git prints transfer counters, **Then** the bar is
   determinate for the current phase and the window shows the phase in words, the counts, the
   size transferred and the speed, as Git's numbers.
3. **Given** a phase in which Git prints nothing (connecting, the server counting, a hook),
   **When** it lasts, **Then** the bar shows activity without a percentage, the phase line says
   what is awaited, and the elapsed time ticks every second.
4. **Given** a pull that puts local changes aside and brings them back afterwards, **When** it
   runs, **Then** the step list shows every step as done, running, pending or skipped, at every
   moment, matching what actually runs.
5. **Given** Git opens a sign-in window of the user's credential helper, **When** it appears,
   **Then** it stays in front of the progress window. Where the window can tell that a sign-in
   window is open, it says "Waiting for you to sign in in another window." and offers to bring
   that window to the front.
6. **Given** a clone started from *Clone*, **When** it runs, **Then** the same window shows its
   progress although the repository has no tab yet.

---

### User Story 2 - Stop an operation safely (Priority: P1)

The user realises the push goes to the wrong remote, or the fetch takes too long, and presses
*Cancel* in the progress window (or on the strip).

- **The window says it is stopping.** Git and every program it started end.
- **Data-restoring steps still run.** Steps that bring back the user's own data (the changes the
  operation put aside) run anyway.
- **The window reports the state left behind**, for example "Nothing was changed".

Where stopping would be unsafe — a local step that is writing into the repository — the window
does not pretend. *Cancel* stays visible but disabled, with the reason: "This step cannot be
stopped safely. It finishes on its own."

**Why this priority**: The maintainer asked for a way to interrupt. An interrupt that is offered
but silently ignored is worse than none, and so is one that kills a write half-way (D3, D5).

**Independent Test**:
- Cancel a slowed fetch, push, clone and pull at several moments.
- Start a commit with a slow hook and a pull with local changes; check what the window offers in
  each step.

**Acceptance Scenarios**:

1. **Given** a running cancellable step, **When** the user presses *Cancel*, **Then**:
   - the button turns into "Cancelling…" at once;
   - Git and its child processes end within 5 s;
   - the window reports the operation as cancelled.
2. **Given** a cancelled pull that had put local changes aside, **When** it ends, **Then** the
   step that brings them back has run and the changes are in the working tree again. If it
   could not run, the window names the stash that still holds them (D4).
3. **Given** a cancelled clone, **When** it ends, **Then** only the folder the clone created is
   gone (449's rule, unchanged).
4. **Given** a running local write step (put aside, bring back, commit, checkout, merge, rebase,
   reset, cherry-pick, revert, *Undo*), **When** the window shows it, **Then** *Cancel* is
   disabled with the reason; neither the strip nor Esc offers a cancel that would be ignored or
   that would kill the step.
5. **Given** a commit whose hook runs long, **When** the user wants to stop it, **Then** *Cancel* is
   disabled with the reason and the window shows the hook's output and the elapsed time (Q3, FR-018).
6. **Given** the user presses *Cancel*, **When** the operation had already finished in the
   meantime, **Then** the window reports the real outcome, not "cancelled".

---

### User Story 3 - Local operations that take long also report what they do (Priority: P2)

Some local operations can take seconds to minutes:
- commits with hooks (linters, tests);
- checkouts of a large branch;
- merges, rebases, stashes, resets, cherry-picks and reverts;
- *Undo*, LFS checkout and repository optimisation.

They use the same window:
- the steps;
- the phase ("Committing", "Updating files 1,240 of 8,000");
- the elapsed time;
- after 15 s without output, "No output from Git for 0:15.";
- the lines Git or a hook printed, in the output area.

**Why this priority**: The maintainer named *commit* among the operations without feedback, and
hooks make commits long in many repositories. It reuses the window of Story 1.

**Independent Test**:
- Commit in a trusted fixture whose pre-commit hook sleeps 20 s and prints lines.
- Check out a branch that changes several thousand files.
- Stage one small file.

**Acceptance Scenarios**:

1. **Given** a commit whose hook runs 20 s, **When** it runs, **Then** the window shows the
   commit, its hook's printed lines in the output area, the elapsed time, the silence note after
   15 s without output, and the reason *Cancel* is disabled (Q3).
2. **Given** a checkout that rewrites thousands of files, **When** Git reports "Updating files",
   **Then** the bar is determinate with the counts.
3. **Given** a stage of one file (well under 0.4 s), **When** it runs, **Then** neither the
   window nor the strip appears and the lists do not move.

---

### User Story 4 - The outcome and Git's messages are in the same place (Priority: P2)

When the operation ends, the user sees the result where they were looking:
- **success**, with the check;
- **failure**: the headline in words that 449 already produces, the failed step marked, the full
  output and *Copy Output*;
- **cancellation**, with the state left behind.

Messages that the remote or a hook printed on a success (for example "Create a pull request for
'x' on …", or a hook's warnings) are not lost: the window stays open with them.

**Why this priority**: Feedback is only half done if the end is unclear. Today a failure appears
as a red line at the bottom of the window, and a successful operation's server messages are only
in the command log.

**Independent Test**: Push to a fixture remote whose hook prints `remote:` lines; push a
rejected branch; cancel a fetch; a successful fetch with no messages.

**Acceptance Scenarios**:

1. **Given** an operation succeeds with nothing worth reading, **When** it ends, **Then** the
   window shows "… finished." with the check for at least 1.5 s of being visible and closes; the
   strip disappears.
2. **Given** an operation succeeds and the remote or a hook printed messages, **When** it ends,
   **Then** the window stays open, the output is expanded and scrolled to the first message, and
   it closes only on the user's request.
3. **Given** an operation fails, also one that ended before the window appeared, **When** it
   ends, **Then**:
   - the window shows the error view: headline, failed step, expanded output, *Copy Output*, and
     *Close* as the default button;
   - the keyboard focus stays where the user was (text typed in the commit box goes on into the
     commit box; Enter does not close the view);
   - closing it also dismisses the red strip;
   - a follow-up question of 449 (Merge / Rebase, Pull / Force push) appears only after the view
     is closed and is never hidden behind it.
4. **Given** any outcome, **When** the user opens the command log, **Then** the commands and
   their output are there as before (449 FR-040 unchanged).

---

### User Story 5 - Keep working while an operation runs (Priority: P3)

A long fetch does not hold the user hostage.

- **Run in background.** *Run in Background* (or Esc, or the close box) hides the progress
  window. The strip at the bottom of the Git window keeps showing the step, the phase, a small
  bar and the elapsed time, and *Details* opens the window again.
- **The Git window stays usable.** Meanwhile the user browses history, reads diffs and switches
  repository tabs.
- **Other tabs work independently.** Another tab can run its own operation, with its own window.

**Why this priority**: It protects what 449's Q024 decided (never freeze the window). Useful,
but the feature already helps without it.

**Independent Test**: Start a slowed fetch in tab A, hide the window, browse history, switch to
tab B and start a fetch there, switch back.

**Acceptance Scenarios**:

1. **Given** the window is open, **When** the user chooses *Run in Background*, **Then** the
   window hides, the strip shows the operation's progress, and *Details* reopens the window
   (activated) with its current state and all output so far.
2. **Given** an operation runs, **When** the user browses history, opens a diff or types in the
   commit box, **Then** the Git window responds as when idle; a command that would start a second
   operation in the same repository is refused as today ("busy").
3. **Given** operations run in two tabs, **When** the user switches tabs, **Then**:
   - the strip shows the active tab's operation with current values;
   - a finished operation of another tab leaves no strip behind;
   - tab A's progress window hides while tab B is active and returns, with current values, when
     tab A is active again;
   - only the active tab's window is visible.
4. **Given** the Git window is minimised during a long operation, **When** the operation runs,
   **Then** the Git window's taskbar button shows its progress (a bar with the phase's
   percentage, or a moving bar), and a failure turns it red until the user closes the error
   view (FR-032).
5. **Given** the window was hidden, **When** the operation fails, **Then** the error view opens
   (or the taskbar button flashes when the Git window is not in the foreground): a failure never
   passes unnoticed.

---

### Edge Cases

- **Quick operations.**
  - No window for operations that end within 1.5 s, and no strip within 0.4 s.
  - An operation that ends just after the window appeared keeps it visible long enough to read
    the end state.
- **No progress at all.** When Git prints no progress (a local remote, a server that sends none):
  the window shows the activity bar, the phase and the elapsed time, never a bar stuck at 0 %.
- **Percent restarts at every Git phase.** The bar follows the current phase and its name
  changes with it; a phase's 100 % is never presented as the operation's end while more phases
  or steps follow.
- **Windows of others come first.** These appear in front of the progress window and get the
  keyboard focus:
  - credential and passphrase prompts of Git's helpers;
  - the plug-in's own questions (Merge / Rebase / Cancel, Pull / Force push, Stash and switch).

  The progress window never re-activates itself on an update.
- **A pull with a setting the two steps cannot reproduce** runs as one non-cancellable step,
  and the window says why (FR-017).
- **Background fetch** stays silent: no window, no strip (449 unchanged).
- **The Git window is minimised or another application is in front.**
  - The progress window hides and restores with the Git window and never appears on another
    monitor than its owner.
  - Its success auto-close starts only once it is actually visible.
  - The taskbar button keeps showing the progress meanwhile (FR-032).
  - A failure, or a long operation ending while the Git window is not in the foreground, flashes
    the taskbar button.
- **The Git window or Tandem Commander is closed** while an operation runs. 449's rules apply
  unchanged:
  - write operation: *Wait for it / Cancel closing*;
  - network operation: cancelled with the window;
  - an installer's update: refused while a write runs.

  The progress window never blocks them, and it is destroyed with its owner.
- **Typing while an operation fails**: the error view appears without taking the focus, so
  the typed text and Enter never reach it by accident (FR-022).
- **A failure on an inactive tab**: the tab shows an error mark; the error view opens when the
  user returns to the tab (FR-022).
- **The repository tab is closed** while its operation runs: 449's tab-closing rules apply; the
  tab's progress window goes with it.
- **Cancel again.** Cancel pressed twice, or while stopping, does nothing more; the window stays
  in "Cancelling…" until Git has ended.
- **Git does not end within 5 s after Cancel**: the window says Git has not stopped yet and keeps
  waiting; it never claims Git stopped.
- **Theme, DPI or monitor change** while the window is open: it repaints in the new theme and
  scale without losing its content.
- **Credentials**: everything shown or copied is redacted exactly like the command log (449
  Q087 / Q088).
- **Very long output** (a hook printing thousands of lines): the window keeps the last 500
  lines; the full output stays in the command log.
- **Unknown phase names** from a newer Git, Git LFS or a hook are shown as Git printed them.
- **Very long names** (repository, branch, remote URL) are shortened at whole characters, with
  the full text in a tooltip — a name is never cut silently (097).

## Requirements *(mandatory)*

### Functional Requirements

#### A. When the window appears and what it belongs to

- **FR-001** Every Git operation the user starts in the Git window MUST report through the
  progress window and the strip. This covers write and network operations of every path that
  starts one: jobs, simple runs, runs with input, *Undo* and *Clone*. Background fetch and the
  window's own reads (refresh, history loading) MUST NOT open the window.
- **FR-002** Timing of the window:
  - It MUST appear when the operation is still running after 1.5 s.
  - It MUST NOT take the keyboard focus when it appears.
  - Once visible, it MUST stay visible for at least 1.5 s or until the user hides or closes it.
  - The strip MUST appear only for an operation still running after 0.4 s.
  - An Options check box ("Show a progress window for operations that take longer", on by
    default) MUST turn the window off for successful and cancelled operations; failures still
    open it (FR-022).
- **FR-003** Relation to the Git window:
  - The window MUST be modeless and owned by the Git window: it minimises and restores with it,
    has no taskbar button and is not in Alt+Tab.
  - It MUST appear centred over the Git window on the same monitor and MUST never be topmost
    over other applications.
  - It MUST NOT disable or freeze the Git window.
- **FR-004** Windows per operation:
  - There MUST be one progress window per running operation: at most one per repository tab,
    plus a clone.
  - Its title MUST name the operation and the repository.
  - The window MUST belong to its repository tab. When another tab becomes active the window
    hides (the operation goes on and the tab shows its busy mark); when the tab is active again
    the window returns in the state the user left it (visible, or hidden in the background).
    So at most one operation window is visible at a time, plus a clone's window, which belongs to
    the Git window as a whole and stays visible on every tab.
  - Each tab MUST keep its own progress state, so the strip always shows the active tab's
    operation with current values, and an ended operation of another tab leaves no strip behind.
- **FR-005** Sending to the background and reopening:
  - *Run in Background* (the default button while running), Esc and the window's close box MUST
    hide the window without affecting the operation.
  - *Details* on the strip and *View > Operation Progress* MUST reopen it, activated, with its
    current state and collected output.
  - A hidden window stays hidden for the rest of that operation except for a failure (FR-022).

#### B. What the window shows while the operation runs

- **FR-006** The window MUST name the operation as the Git Client's menus do, the repository,
  and where they apply the branch, the remote and the target (for example "Push main →
  origin/main", "Clone https://… into D:\src\x").
- **FR-007** For an operation of two or more steps, the window MUST list the steps in words with
  the state of each: done, running, pending, failed or skipped. The list MUST match what
  actually runs; a skipped step (for example nothing to bring back) shows as skipped. The state
  MUST be given by an icon and a word, never by colour alone.
- **FR-008** The window MUST show the current phase:
  - Git's and Git LFS's known phase names, translated;
  - unknown names as Git printed them;
  - server-side phases marked as the server's;
  - an own text for phases in which Git prints nothing: contacting the remote, waiting for a
    sign-in where it can be told, running the step, a hook running.

  Lines that are not progress MUST NOT become the phase.
- **FR-009** The bar:
  - It MUST be determinate for the current phase when Git reports a percentage, and show
    activity without a value otherwise.
  - It MUST NOT run backwards within a phase.
  - It MUST NOT present a phase's 100 % as the end of the operation while more phases or steps
    follow.
- **FR-010** When Git reports them, the window MUST show the counts ("450 of 1,000"), the amount
  transferred and the speed, as Git's numbers, with locale digit grouping.
- **FR-011** The window MUST show the elapsed time of the operation, updated every second
  (`m:ss`, `h:mm:ss` past an hour).
- **FR-012** The window MUST NOT show an estimate of the remaining time, neither for the
  operation nor for a phase. What is left is shown by the step list (FR-007), the phase's
  percentage (FR-009) and the counts (FR-010). *(Q1)*
- **FR-013** The window MUST offer the operation's output, hidden by default and expandable
  (*Show Output*):
  - the lines of Git and of hooks, with each step's command line, redacted;
  - monospaced;
  - a progress line rewritten in place, not repeated;
  - the last 500 lines;
  - *Copy Output*;
  - following the newest line unless the user scrolled up.
- **FR-014** When Git has printed nothing for 15 s the window MUST say so ("No output from Git for
  0:15.", counting on) without implying a failure.
- **FR-015** Screen updates MUST be coalesced (at most 10 per second) so a fast progress stream
  costs the Git window no responsiveness.

#### C. Cancelling

- **FR-016** Which steps can be cancelled:
  - *Cancel* MUST be enabled exactly when the **current step** can be stopped safely: network
    transfers (fetch, push, clone, the transfer part of a pull per FR-017, Git LFS fetch / pull /
    push transfers) and reads.
  - Cancelling MUST be decided per step, not per operation: a local write step of a network job
    (put aside, bring back, the merge or rebase of a pull) MUST NOT be killable (D3).
  - *Cancel* MUST be disabled, still visible, with the reason for every other step, and the strip
    MUST omit it then (D5).
  - No cancel request may be accepted and then ignored; this covers runs with input that offer
    *Cancel* today without being cancellable.
- **FR-017** The cancel boundary of a pull: a pull MUST run as two steps.
  - The first step downloads from the remote, as a fetch. It is cancellable.
  - The second step merges, rebases or fast-forwards the branch onto what was downloaded. It is
    a local write and is not cancellable.
  - The two steps MUST give the same result as one pull for every pull configuration 449
    supports: the repository's pull settings and the branch's rebase setting; fast-forward only;
    the merge / rebase answer the plug-in remembered; an explicit remote and branch; the upstream
    of the branch; tags; and the remote's prune setting.
  - The answer to "branches diverged" (Merge / Rebase / Cancel, 449 FR-077) MUST still be
    asked when nothing is configured.

  The plan proves the equivalence with a test of each configuration against one pull. *(Q2)*
  - A configuration that the two steps cannot reproduce exactly (the plan lists them; for
    example submodule recursion after the pull, an interactive rebase setting, a setting the
    plan's equivalence test does not cover) MUST be recognised before the pull starts. For it
    the plug-in runs one pull as today, as a single step that is not cancellable, and the
    window says "This pull cannot be stopped safely with this repository's settings." in
    place of the usual reason.
- **FR-018** A commit's hooks: a commit, its hooks included, MUST NOT be cancellable (449
  Q011 / WF-Q45). While it runs, *Cancel* is disabled with the reason, and the window shows the
  hook's output (FR-013), the elapsed time (FR-011) and the silence note (FR-014). *(Q3)*
- **FR-019** What happens when the user cancels:
  - *Cancel* MUST change to "Cancelling…" at once and end Git and every program it started.
  - The window MUST report the end within 5 s, or say that Git has not stopped yet.
  - Steps that restore the user's data (bringing back the changes the operation put aside) MUST
    still run after a cancel.
  - The window MUST say the state left behind: nothing changed; the clone folder removed; the
    stash that still holds the user's changes, named, if bringing them back failed (D4).
  - A cancel that arrives after the operation ended MUST NOT turn its outcome into "cancelled".
  - A cancel MUST NOT end in a message box (D8).
- **FR-020** Esc in the Git window MUST NOT cancel a running operation (D9); cancelling always
  needs the explicit *Cancel* of the window or the strip.

#### D. The end of the operation

- **FR-021** On success the window MUST show "… finished." with a check, then close after 1.5 s
  of being visible. Exceptions:
  - If the remote or a hook printed a message, or the user interacted with the window, it MUST
    stay open with the output expanded at the first message until the user closes it.
  - A window that was hidden MUST NOT reopen on success; the strip shows the success note for a
    few seconds instead, with *Show Message* when there was one.
- **FR-022** On failure:
  - The window MUST become the error view, shown also when it was hidden or never shown, if the
    Git window is in the foreground and the operation's tab is active.
  - The error view MUST NOT take the keyboard focus: keystrokes keep going where the user was
    typing. It plays the error sound (as 449's error panel does) and is announced to screen
    readers; F6 or a click moves the focus into it.
  - If the Git window is not in the foreground, its taskbar button flashes and the view opens
    when the user returns.
  - If the operation's tab is not active, the tab MUST show an error mark until the user returns
    to it; the error view then opens on that tab.
  - The view MUST contain: the failure headline in words (449's headlines, such as push rejected
    or authentication failed); the failed step marked; the note on kept local changes where it
    applies; the expanded output; *Copy Output*; and *Close* as the default button.
  - *Close* MUST also dismiss the strip's error panel: one acknowledgement.
- **FR-023** Follow-up questions of 449 that a result triggers (diverged pull, rejected push,
  stash conflicts) MUST appear after the progress window has closed, owned by the Git window,
  with the keyboard focus; two windows never compete.
- **FR-024** The command log MUST keep receiving every command with its output as before (449
  FR-040).

#### E. Fit with the Git Client and the program

- **FR-025** The window MUST look like the Git Client's own dialogs:
  - its layout rule: 8 DIP grid, buttons at the bottom right, default first;
  - its palette, fonts and Fluent 2 icons, with any new icon in Light and Dark variants;
  - Light, Dark and High Contrast;
  - correct scaling at 100 %, 150 % and 200 % and across monitors of different scale.

  This follows constitution VI and the visual spec of `research/ux-design-proposal.md` §3–4.
- **FR-026** Keyboard: the window MUST be fully usable by keyboard. Tab order covers every
  control, and every button has a mnemonic. F6 in the Git window cycles into the visible
  progress window or error view and back. Esc hides the window while running and closes it
  after the end. Enter is the default button, never Cancel.
- **FR-027** Screen readers: the window, the phase, the bar and the values MUST have accessible
  names, and the bar MUST report its value. A change of step or phase, and the end of the
  operation, MUST be announced; a percentage change is not.
- **FR-028** All new user-visible texts MUST come from the plug-in's string table and be
  translated into every enabled language in the same change (CLAUDE.md rule 084). Texts holding
  Git terms are pinned against machine translation, as 449 did.
- **FR-029** Nothing shown or copied may contain a password or token (449 Q087). The window's
  output lives in memory only and is gone when the window closes; the command log keeps its own
  copy as before.
- **FR-030** Scope of change:
  - The feature MUST NOT change what Git does for an operation. Allowed: Git's own progress
    options on commands that support them, and the two-step pull of FR-017, with the same
    result as one pull for every pull configuration 449 supports.
  - The safety rules of the arguments, the untrusted-repository protections, and 449's journal
    and *Undo* MUST stay as they are.
  - The feature MUST NOT add network communication, so `PRIVACY.md` does not change in
    substance.
- **FR-031** Independent UX/UI review in every phase (plan, implementation, closing):
  - An independent UX/UI review agent MUST check the design or the built window against the Git
    Client's concept and look and against the checklist of `research/ux-design-proposal.md` §8.
  - The check uses screenshots in Light, Dark and High Contrast at 100 % and 150 %.
  - Its findings are recorded in the feature's `fix-log.md` and resolved before the feature
    closes.

- **FR-032** The Git window's taskbar button MUST show the progress of the operation of the
  active tab, or of a clone:
  - the current phase's percentage as a normal (green) bar when Git reports one;
  - a moving bar without a value while Git reports no numbers;
  - a red (error) state after a failure, until the user closes the error view;
  - nothing when no operation runs and no failure waits.

  It follows the active tab on a tab switch, like the strip (FR-004). It runs locally only and
  stores nothing. *(clarify 2026-12-04)*

### Key Entities

- **Operation run**: one user-started Git operation in one repository tab (or a clone).
  Attributes: operation name, repository, branch / remote / target, steps, start time, state
  (running, cancelling, succeeded, failed, cancelled), window state (not yet shown, visible,
  hidden), outcome note, failure headline.
- **Step**: one Git command of the run. Attributes: what it does in words, whether it can be
  cancelled, whether it restores the user's data (runs also after a cancel), its state.
- **Progress snapshot**: the latest phase, percentage, counts, amount, speed, and the time of the
  last output (for the silence note).
- **Output buffer**: the run's recent output lines, redacted, bounded to 500, memory only.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001** Every operation path listed in `research/current-state.md` shows its progress: an
  operation running longer than 1.5 s has its window visible by 1.7 s (strip by 0.6 s); 100 % of
  the paths.
- **SC-002** While an operation runs, no visible element of the window stays unchanged for more
  than 1 s (elapsed time, activity bar, values), also through phases in which Git prints nothing.
- **SC-003** After *Cancel* on a cancellable step, Git and all its child processes have ended and
  the window shows the outcome within 5 s, in 100 % of the probe runs. After a cancelled pull
  that had put local changes aside, the changes are back in the working tree in 100 % of the runs.
- **SC-004** *Cancel* is never enabled for a step that will not be stopped or must not be stopped,
  and no cancel request is ignored: checked for every operation of the Git Client.
- **SC-005** Operations that end within 0.4 s show neither the window nor the strip: stage,
  unstage and a small commit give 0 windows and 0 strips in 20 runs each.
- **SC-006** The Git window answers input within 100 ms while an operation runs, with the window
  open or in the background.
- **SC-007** The independent UX/UI review checklist (proposal §8) passes in Light, Dark and High
  Contrast at 100 % and 150 %, with no open finding of severity ≥ 4 at closing.
- **SC-008** From the window alone, a person can tell whether a pull is still working, which step
  it is in, and whether it succeeded, failed or was cancelled. This is a manual check owed before
  the release.

## Assumptions

- **Base.** The Git Client of 449 is the base. Its operation paths, cancel mechanism, command log,
  failure headlines, follow-up questions and closing rules stay and are reused.
- **Git output.** Git runs with the C locale (449 forces it), so its phase names are English and
  can be recognised; the window translates the known ones.
- **Progress granularity.** Git reports progress per phase, by object or file count. The number
  and length of phases are not known in advance, so the bar is per phase (FR-009) and an overall
  percentage is not shown.
- **Sign-in.** Whether a credential helper waits for the user can only sometimes be told (a
  visible window of a program Git started). Where it cannot, the window says "Contacting …" with
  the elapsed time.
- **Probes.** Probes run on the hidden desktop with fixture remotes: a local remote, slowed for
  transfers; a trusted fixture with a slow hook; and a fake credential helper that opens a window.
  Owed to a person before the release:
  - real HTTPS / SSH remotes;
  - a real slow network;
  - High Contrast and 150 % / mixed DPI on the person's screen;
  - a real Git Credential Manager prompt.
- **Defaults.** The values 1.5 s window delay, 0.4 s strip delay, 1.5 s success display, 15 s
  silence note, 5 s cancel deadline and 500 output lines are defaults chosen here. They are
  constants; the only new option is the check box of FR-002.
- **No interface change.** The plug-in interface version stays (the Git Client's own window).
  There is no new network communication.
