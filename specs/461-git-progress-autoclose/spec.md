# Feature Specification: Git Client operations — mandatory progress window, repository locked, auto-close after a clean success

**Feature Branch**: `461-git-progress-autoclose`
**Created**: 2026-12-10
**Status**: Draft
**Input**: User description (maintainer, in Czech): "Na základě zjištění v kontextu opravíme a
sjednotíme chování oken. Každá operace, která je prováděna s Gitem (pull, push, commit, fetch a
další) ihned při spuštění zobrazí pop-up okno, ve kterém je zobrazován stav průběhu. V případě,
že operace doběhne zcela v pořádku bez jakékoliv potřeby interakce s uživatelem a skončí
úspěšným zakončením, tak se okno automaticky samo ihned zavře. Toto automatické zavírání ale
půjde v nastavení programu, resp. v nastavení Git Client pluginu vypnout. Výchozí chování bude,
že okna se při dokončení úspěšné operace sama zavřou (ale jak jsem říkal, v nastavení půjde
změnit). Veškeré doplňující otázky směruj na povinnou fázi clarify, ve které se můžeš zeptat
na mnohem více otázek než je výchozí počet 5."

In short: every Git operation the user starts locks its repository at once and, from 0.3 s,
shows a veil over the repository's views and the mandatory progress window above it; a run
that ends cleanly closes the window at once; a new option of the Git Client turns that
auto-close off (on by default). Clarify added the lock and the veil (maintainer's input).

## Background — what the investigation found (2026-12-10)

The maintainer reported that after a *Pull* the progress window "sometimes closes by itself
after a while, sometimes stays open". Three independent agents analysed the code, the
specification of feature 451 and measured about 100 pulls on the hidden desktop. Findings,
which this feature fixes:

- **The window appears only for an operation still running after 1.5 s** (451 FR-002). A
  shorter one shows no window; the same operation may or may not show one depending on the
  network.
- **On success the window closes 1.5 s after it was visible**, unless one of these holds — and
  none of them is visible to the user:
  - the window was **activated even once** (a click, also during the run; *Show Output*; a
    move; *Cancel* in the window) — it then stays until closed;
  - the **mouse pointer rests over the window's rectangle** (including its invisible resize
    border) — the countdown waits and restarts 1.5 s after the pointer leaves ("closed after a
    while"); after *Pull* from the dialog the pointer is left right below the window;
  - Git or the server printed **a line counted as a message** (`remote:` other than progress,
    `hint:`, `warning:`, any stderr of a commit, a hook's output) — measured: stays;
  - a **sign-in question owned by the visible window** ends with Windows activating the window
    — it then stays; when Git asked within the first 1.5 s it closes: the outcome depends on
    timing (code analysis, not measured).
- **A cancel from the window keeps it open**, contradicting 451's own "shown 1.5 s, then
  closes" (measured: stays).
- **A success on a tab that is not active at the end is dropped**: it is never shown again,
  also not via *View > Operation Progress* (measured).
- **The hover check ignores a failure of reading the pointer's position** (it fails on a secure
  or locked desktop; measured on the hidden desktop).
- **A progress window created while a sign-in question is open can cover the question** and
  stays clickable (code analysis; against 458 R7-2).
- The window never says that it will close, nor why it stayed.

The rules have not changed since 451 (no regression); the "any activation keeps it" and the
hover pause were decided by agents' reviews, never by the maintainer. Raw measurements: the
`research/measure-2026-12-10/` (probe script and raw results), summary in
`research/investigation-2026-12-10.md`.

## Clarifications

### Session 2026-12-10

- Maintainer's input at the start of clarify (verbatim, Czech): "ještě je potřeba zajistit, že
  když probíhá daná operace, tak uživatel nemůže interagovat s repozitářem - s historií,
  větvemi, atd.. prostě to musí být jakoby modální okno, klidně může být přes relevantní UI
  pohledy repozitáře nějaký zašedlý nebo naopak lehce bílý panel jakoby zakrytí, že probíhá
  operace a nad tím pak toto povinné pop-up stavové okno" → **while an operation runs, the
  repository cannot be used: a veil covers the repository's views and the mandatory progress
  window sits above it (modal in effect).** (FR-018 – FR-021, User Story 5)
- Q: What is locked while an operation runs in one tab — only that repository's tab, or the
  whole Git window? → A: **only that repository's tab**: its views and every command aimed at
  it (toolbar, menu); switching to other tabs, working in them, opening a new tab, moving,
  minimising and closing the Git window stay possible. The progress window hides when another
  tab becomes active and comes back with the tab. (FR-018, FR-022)
- Q: Does the progress window keep *Run in Background* (hiding it during the run), or must it
  stay visible while the operation runs? → A: **mandatory: *Run in Background* is removed;
  during the run Esc and the close box do nothing; the default button is *Cancel* when the
  operation can be cancelled; the window hides only with its tab (another tab active) or with
  the minimised Git window.** (FR-020, FR-010)
- Q: What does the veil over the locked views look like? → A: **by theme: a light white veil
  in the Light theme, a light dark veil in the Dark theme; the content beneath stays readable;
  no text or indicator on the veil itself.** (FR-019)
- Q: Does a very fast operation (under 100–200 ms) show the veil and the window too, at the
  cost of a flash? → A: **the lock starts at once; the veil and the window appear when the
  operation has run 0.3 s; an operation ending sooner shows neither (a failure always opens
  the window).** (FR-002, FR-018, SC-001, SC-004)
- Q: Does the window close itself after a success when Git or the server sent a message worth
  reading (a pull request link, `warning:`, `hint:`, a hook's output)? → A: **no: it stays
  open with the output expanded at the first message and says why, whatever the auto-close
  option.** (FR-008, FR-014)
- Q: Does a successful operation that asked the user something during its run (sign-in, merge
  or rebase, force push, stash, conflicts) keep its window open? → A: **yes: any question
  answered during the run makes the success not clean; the window stays and says the operation
  needed an answer.** (FR-007, FR-014)
- Q: What does the window do after the user cancels the operation? → A: **it stays open with
  "… was cancelled." and what the cancel left, until the user closes it; the veil and the lock
  last until then; the same wherever the cancel came from.** (FR-009)
- Q: What happens to a result the window keeps (message, question, cancel, auto-close off)
  when the operation ends in a tab that is not active? → A: **the tab is marked that a result
  awaits; on return the window shows with the result and the veil, and the lock lasts until it
  is closed; a clean success in an inactive tab just unlocks it quietly.** (FR-015)
- Q: Are the separate diff windows opened from the repository locked during the operation too?
  → A: **yes, like the tab: the same veil over their content and no actions; they can still be
  moved, minimised and closed.** (FR-023)
- Q: Do the background fetch and the automatic refresh lock the repository, and what happens
  when the user starts an operation while a background fetch runs? → A: **background work
  stays silent (no veil, no window); an operation started during a background fetch locks the
  repository, shows its window saying it waits for the background download, and continues by
  itself when it ends — no "busy" message.** (FR-001, FR-024)
- Q: Is there a short confirmation after the window closed itself on a clean success? → A:
  **yes: the strip at the bottom of the Git window shows "✓ <operation> finished." for 4 s,
  then hides; nothing blocks.** (FR-025)
- Q: Does the window still close at once after a clean success when the user expanded the
  output during the run, or scrolls / selects in it? → A: **yes, always: expanding, scrolling
  or selecting changes nothing; only the outcome and the option decide.** (FR-005)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Every Git operation shows its progress (Priority: P1)

The user starts any Git operation of the Git Client — *Pull*, *Push*, *Fetch*, *Commit*,
*Checkout*, *Merge*, *Rebase*, a stash, a tag, a branch operation, *Clone*, … The progress
window appears as soon as the operation has run 0.3 s, every time, so the user always sees
that the program is working and what it is doing; only operations too fast to notice show
nothing.

**Why this priority**: Today the window appears only after 1.5 s, so the same operation
sometimes shows a window and sometimes does not. The maintainer wants one predictable
behaviour; everything else builds on the window being there.

**Independent Test**: Start a fast operation (stage of one file) and a slow one (a pull over a
slowed fixture remote); the fast one shows nothing, the slow one shows the window and the veil
at 0.3 s.

**Acceptance Scenarios**:

1. **Given** the Git window with a repository tab, **When** the user starts a pull that runs
   longer than 0.3 s, **Then** the progress window is visible at 0.3 s (SC-001) and shows the
   operation, its steps and its phase as today.
2. **Given** any operation listed in FR-001 running longer than 0.3 s, **When** the user starts
   it, **Then** the window appears the same way, whether the operation lasts 0.5 s or 5
   minutes; an operation ending before 0.3 s successfully shows nothing.
3. **Given** the user typing in the Git window (e.g. the commit message), **When** a window
   appears, **Then** the keyboard focus stays where it was (the window never takes the focus
   when it appears, as 451).

---

### User Story 2 - A clean success closes the window at once (Priority: P1)

When an operation ends successfully, without having needed anything from the user and without
anything to read, the window closes by itself immediately — always, regardless of where the
mouse pointer is, whether the user clicked the window, moved it or looked at the output.

**Why this priority**: This is the defect reported: the window closed "sometimes after a while,
sometimes never". The outcome must depend only on how the operation ended and on the option.

**Independent Test**: Repeat the same successful pull ten times, each time with a different
"disturbance" (pointer over the window, a click into it during the run, the window moved, the
output expanded); each time the window closes at the end.

**Acceptance Scenarios**:

1. **Given** a pull that ends successfully with ordinary Git output (fast-forward, already up
   to date, merge, rebase), **When** it ends, **Then** the window closes at once (SC-002).
2. **Given** the mouse pointer resting over the window at the end, **When** the operation ends
   successfully, **Then** the window closes at once all the same.
3. **Given** the user clicked into the window or moved it during the run, **When** the
   operation ends successfully, **Then** the window closes at once all the same.
4. **Given** the operation failed, **When** it ends, **Then** the window stays open as the
   error view until the user closes it (unchanged from 451).
5. **Given** the operation ended successfully but needed the user on the way (see FR-007) or
   Git / the server printed a message (see FR-008), **When** it ends, **Then** the window
   behaves as FR-007 / FR-008 decide.

---

### User Story 3 - The user can turn the auto-close off (Priority: P2)

A user who wants to read every result turns off "close the window after a successful
operation" in the Git Client's options. From then on, the window of a successful operation
stays open in its "finished" state until the user closes it.

**Why this priority**: Requested explicitly; the default (on) covers the main case.

**Independent Test**: Turn the option off, run a successful pull, the window stays with
"Pull finished." until *Close*; turn it on again, the next pull's window closes at once.

**Acceptance Scenarios**:

1. **Given** a new or upgraded configuration, **When** the user opens the Git Client options,
   **Then** the auto-close option is on.
2. **Given** the option off, **When** an operation ends successfully, **Then** the window stays
   open in its finished state until the user closes it (*Close*, Esc, the close box).
3. **Given** the option changed while an operation runs, **When** that operation ends, **Then**
   the option's value at the end decides.
4. **Given** the option off and the program restarted, **When** an operation ends
   successfully, **Then** the window stays (the option is kept).

---

### User Story 4 - The window says what will happen (Priority: P3)

When the window stays open after a success, it says why (a message to read, a question was
answered, the option is off); the user never wonders whether it will still close.

**Why this priority**: The "random" impression came from rules the user could not see. With
the simpler rules this is a small addition.

**Independent Test**: Make the window stay for each reason in turn; each time its text names
the reason.

**Acceptance Scenarios**:

1. **Given** a success that keeps the window open, **When** it ends, **Then** the window's note
   names the reason (message received / option off / …) and *Close* is the default button.

---

### User Story 5 - The repository is locked while an operation runs (Priority: P1)

While an operation runs, the user cannot work with the repository — not with its history,
branches, changes, stashes, tags or remotes. A veil in the theme's colour (light white in
Light, light dark in Dark) covers the repository's views to show that an operation is in progress, and the mandatory progress
window sits above it. When the operation ends and the window closes, the veil goes and the
repository is usable again.

**Why this priority**: Requested by the maintainer; without it the user can start reading or
acting on a state the running operation is changing.

**Independent Test**: Start a slow pull; try to click the history, a branch, a changed file,
use the keyboard in the views, a context menu, a toolbar command for the repository; nothing
reacts. At the end the veil is gone and everything reacts again.

**Acceptance Scenarios**:

1. **Given** an operation running, **When** the user clicks or types into any of the
   repository's views, **Then** nothing in the repository reacts and the veil is visible over
   the views.
2. **Given** an operation running, **When** it ends and its window closes, **Then** the veil
   disappears at the same moment and the views react again.
3. **Given** an operation that failed, **When** its error view is open, **Then** the veil stays
   until the user closes the error view.

### Edge Cases

- **An operation on a tab that is not active when it ends**: a clean success unlocks the tab
  quietly; a kept result marks the tab and shows with the veil on return (FR-015).
- **The Git window minimised or another application in front at the end**: a clean success
  closes the window all the same; the taskbar button's progress ends as today.
- **The user cannot hide the window during the run** (*Run in Background* is removed, FR-020);
  it is hidden only by another active tab or a minimised Git window.
- **A follow-up question after the operation** (pull diverged → merge or rebase, push rejected
  → force push, a stash that could not be applied, …): the window is hidden while the question
  is asked (as today), the veil and the lock stay; after the answer the window stays open
  (FR-007).
- **A sign-in question during the operation** (457): it must never be covered by the progress
  window, and answering it must not by itself decide whether the window stays (FR-007, FR-011).
- **The user cancels**: see FR-009.
- **Two operations in two tabs at once, plus a clone**: each has its own window as today; the
  rules apply to each separately.
- **Very fast operations** (stage one file, < 0.3 s): no veil, no window; the repository is
  locked for the operation's few milliseconds only; no flicker, no focus change (SC-004).
- **The auto-close option is off and the operation ends before 0.3 s**: nothing was shown, so
  nothing is kept open (FR-002 wins over FR-013); a message or a question still keeps the window
  (FR-007, FR-008), because otherwise it would be lost (plan R2).
- **An operation ending just after 0.3 s**: the veil and the window appear and, after a clean
  success, disappear at once — a short flash is accepted for this narrow band.
- **A configuration with 451's "Show a progress window for long operations" off**: the stored
  value is ignored; the window is mandatory (FR-010).
- **Background fetch** and the tab's own refresh are not operations the user started and show
  no window; an operation started during a background fetch waits for it (FR-024).

## Requirements *(mandatory)*

### Functional Requirements

**Which operations, and when the window appears**

- **FR-001**: Every operation the user starts in the Git Client that runs Git through the
  Git Client's operation runner — *Pull*, *Push*, *Fetch*, *Commit*, *Checkout*, *Merge*,
  *Rebase*, *Cherry-pick*, *Revert*, *Reset*, stash operations (stash, apply, pop, drop), tag
  and branch operations (create, rename, delete), *Stage* / *Unstage* / *Discard* / *Mark
  Resolved*, *Undo*, Git LFS operations, *Optimize*, *Continue* / *Abort* of an operation in
  progress, configuration changes run through Git, and *Clone* — MUST lock its repository
  (FR-018) and show the progress window (FR-002).
- **FR-002**: The window and the veil MUST appear when the operation has run **0.3 s** — the
  1.5 s delay of 451 (FR-002 there) is replaced. An operation that ends sooner shows neither,
  except a failure, which always opens the window as the error view. The lock (FR-018) starts
  at the operation's start, not at 0.3 s. The strip at the bottom of the Git window and the
  taskbar progress keep their behaviour during the run (the strip's success note: FR-025).
- **FR-003**: The window MUST NOT take the keyboard focus when it appears and MUST NOT become
  the foreground window by appearing (unchanged from 451).

**When the window closes**

- **FR-004**: When an operation ends successfully (its exit is a success) and none of FR-007 /
  FR-008 applies and the auto-close option is on, the window MUST close immediately, without a
  "finished" pause.
- **FR-005**: The decision of FR-004 MUST depend only on how the operation ended, on FR-007 /
  FR-008 and on the auto-close option. It MUST NOT depend on the mouse pointer's position, on
  the window having been activated, clicked, focused, moved, resized or scrolled, on the output
  being expanded, nor on how long the operation ran.
- **FR-006**: A failed operation MUST keep the window open as the error view until the user
  closes it (451 FR-022 unchanged, including its rules for a hidden window and an inactive tab).
- **FR-007**: An operation that needed the user during its run or at its end — a question of
  the program (merge or rebase, force push, conflicts, a stash left, …) or a sign-in — is not a
  "clean" success: the window MUST stay open after its success, showing the result, until the
  user closes it, whatever the auto-close option; its note says the operation needed an
  answer. Counted: every question the Git Client asks between the start and the end of the run
  (sign-in, merge or rebase, force push, a stash left behind, conflicts) and every prompt of
  Git's own the run waited for. (Maintainer's words: "bez jakékoliv potřeby interakce s
  uživatelem".)
- **FR-008**: A success after which Git or the server sent a message worth reading (451's
  message rule: `remote:` text other than progress, `hint:`, `warning:`, a hook's output) is
  not a "clean" success: the window MUST stay open with the output expanded at the first
  message until the user closes it, as today, whatever the auto-close option; its note says a
  message was received.
- **FR-009**: A cancelled operation MUST keep the window open with "… was cancelled." and what
  the cancel left, until the user closes it, whatever the auto-close option and wherever the
  cancel came from (the window, the strip, a menu command); the veil and the lock last until
  the window is closed.
- **FR-010**: The 451 option "Show a progress window for long operations" MUST be removed from
  the options (the window is mandatory, FR-020); a stored value of it is ignored.
- **FR-011**: A progress window MUST never cover a sign-in question or another question of the
  Git Client that is open; a window appearing while such a question is open MUST stay behind it
  and not accept input until the question is answered.

**The option**

- **FR-012**: The Git Client's options MUST offer a check box, on by default, "Close the
  progress window when an operation succeeds" (final wording with the translations). It MUST be
  stored with the Git Client's other options, kept across restarts, carried by the settings
  export / import as the other options are, and a configuration without the value MUST read it
  as on.
- **FR-013**: With the option off, the window of every successful operation that ran 0.3 s or
  longer MUST stay open in
  its finished state ("… finished." with the result) until the user closes it; Esc, *Close* and
  the close box close it.

**Information**

- **FR-014**: When a success keeps the window open, the window MUST name the reason in its note
  (a message was received; the operation needed the user; the auto-close is off in the
  options).
- **FR-015**: A result the window keeps open MUST NOT be lost because its tab was not active at
  the end: the tab MUST carry a mark that a result awaits, and when the user returns to it the
  window MUST show with the result and the veil; the tab stays locked until the window is
  closed. A clean success in an inactive tab unlocks the tab without showing anything (as a
  failure, 451's error mark and error view are unchanged).
- **FR-025**: After the window closed itself on a clean success (and only then — also when the
  operation ended before 0.3 s and showed no window), the status bar at the bottom of the Git
  window MUST show "✓ <operation> finished." for 4 s while the operation's tab is active, then
  "Ready" again; it never takes the focus and blocks nothing. A new operation replaces it. (Plan
  R7: the status bar, not the progress strip, whose appearance changes the views' height.)

**The repository is locked while an operation runs**

- **FR-018**: While an operation runs (from its start until its window closes), the user MUST
  NOT be able to interact with the repository's views — history, branches, changes, stashes,
  tags, remotes, file lists, their context menus and keyboard — nor start a command on the
  repository.
- **FR-019**: A veil MUST cover the repository's views for the same time: a semi-transparent
  layer in the theme's background colour — light white in the Light theme, light dark in the
  Dark theme (and the system colours in High Contrast) — with the views readable beneath it and
  no text or indicator of its own (the progress window above it says what runs).
- **FR-020**: The progress window MUST sit above the veil for the whole run and is mandatory:
  *Run in Background* is removed; while the operation runs, Esc and the window's close box do
  nothing; the default button is *Cancel* when the operation can be cancelled (none otherwise).
  The window hides only when another tab becomes active or the Git window is minimised, and
  comes back with them.
- **FR-021**: The veil and the lock MUST end at the same moment the window closes (a clean
  success: at once; otherwise when the user closes the window).
- **FR-022**: The lock MUST apply only to the tab of the repository the operation runs in.
  The tab bar, the other tabs (and their own operations), opening a new tab, and moving,
  minimising and closing the Git window MUST stay usable. Commands of the toolbar and menu that
  act on the locked repository MUST be unavailable while its tab is active. The progress window
  belongs to its tab: it hides when another tab becomes active and shows again, with the veil,
  when the tab is active again.
- **FR-023**: Every separate window of the Git Client opened from the locked repository (the
  diff windows) MUST be locked for the same time: the same veil over its content, none of its
  actions (stage / unstage / discard lines, refresh, compare) available; it can still be moved,
  minimised and closed. Its lock ends with the repository's.
- **FR-024**: Background work of the Git Client (the background fetch, the automatic refresh,
  loading the history, reading the status) MUST NOT lock the repository nor show the veil or
  the window. An operation the user starts while a background fetch of the same repository
  runs MUST NOT be refused: it locks the repository at once, its window (from 0.3 s) says it
  waits for the background download to finish, and it starts by itself when it ends.

**Compatibility**

- **FR-016**: The change MUST NOT change the plug-in interface, the Git commands run, the
  journal, the strip's failure panel, the taskbar progress or the behaviour of failures.
- **FR-017**: All new or changed user-visible texts MUST be translated in every enabled
  language, the hint under the option in the Git Client's options MUST describe the new rule,
  and the Git Client's help page MUST describe the window's rules.

### Key Entities

- **Operation run**: one user-started Git operation with its steps, its outcome (success,
  failure, cancelled), whether it needed the user, whether it produced a message, and its
  progress window.
- **Auto-close option**: a per-user Git Client option (on / off, default on).
- **Repository lock**: per repository (its tab and its diff windows), from an operation's start
  until its window closes; shown by the veil from 0.3 s.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: For every operation of FR-001 still running at 0.3 s, the progress window and
  the veil are visible at 0.3 s (± 0.1 s) after the user's command (measured by a probe, 10
  runs of each of pull, push, fetch, commit, checkout over a slowed fixture).
- **SC-002**: With the option on, the window of a clean successful operation is gone within
  0.2 s of the operation's end in 100 % of runs — measured over at least 30 pulls with the
  pointer over the window, a click into the window during the run, a moved window and the
  output expanded (today: anything from 1.5 s to "never").
- **SC-003**: With the option off, the window of a successful operation is still open 30 s
  after its end in 100 % of runs.
- **SC-004**: A successful run under 0.3 s shows no veil and no window and causes no focus
  change (a probe samples the screen and the focus during and after the run).
- **SC-005**: The same operation with the same outcome gives the same window behaviour in 100 %
  of repetitions (no case where it "sometimes stays").
- **SC-006**: A failure keeps its error view in 100 % of runs (451's failure rows of the probe
  pass unchanged).
- **SC-007**: During a run, 100 % of clicks, keys and context-menu requests aimed at the locked
  tab's views and its diff windows are without effect, while the same input in another tab
  works; the veil is present from 0.3 s until the window closes (probe: a slow pull, input
  sent to each view).

## Assumptions

The agent's defaults of the first draft; clarify (session 2026-12-10) settled them as marked.

- **A1** — The 451 option "Show a progress window for long operations" is removed: the window
  is mandatory now (clarify Q2), so the option has nothing left to turn off.
- **A2** — (confirmed, clarify Q10) Only operations the user started lock and show the window.
- **A3** — (confirmed, clarify Q6) Any question during the run keeps the window open.
- **A4** — (confirmed, clarify Q5) A success with a message keeps the window open.
- **A5** — (confirmed, clarify Q7) A cancel keeps the window open.
- **A6** — (confirmed, clarify Q8) A kept result of an inactive tab marks it and shows on return.
- **A7** — (decided, clarify Q4) The window and the veil appear at 0.3 s; no minimum display
  time; a clean success closes as soon as its end is known.
- **A8** — (decided otherwise, clarify Q11) The strip confirms a clean success for 4 s.
- **A9** — (confirmed, clarify Q12) Interacting with the window never keeps it open.
- **A10** — The window rules apply to the clone window as well; a clone has no repository tab
  yet, so there is nothing to lock and no veil.

## Dependencies

- Feature 451 (the progress window, its rules and its probe), 455 (audit
  regression of 451), 457 / 458 (sign-in question and its owner window), 459 (always a tab).
- The *Manual checks owed before the next release* item's 451 line ("a finished window closes
  itself after a few seconds and a failure stays") changes with this feature.
