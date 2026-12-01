# Feature Specification: Live run - a Narrative view that tells the run as a plain-language story in bubbles

**Feature Branch**: `436-live-run-narrative`
**Created**: 2026-12-01
**Status**: Draft
**Input**: User description: "Backlog item live-run-a-narrative-view-that-tells-the-run-as-a-plain - implement exactly what it describes (Live run: a Narrative view that tells the run as a plain-language story in bubbles)." From backlog item live-run-a-narrative-view-that-tells-the-run-as-a-plain.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Follow a run as a plain-language story (Priority: P1)

The maintainer watches an autonomous run of a backlog item in the backlog app's live run dashboard.
The Story view lists every step with labels, tool calls and outcome marks; to see where the run is
and why, the reader has to know the trace's vocabulary. A new **Narrative** view next to Story tells
the same run the way a person would explain it to a manager: a sequence of short messages, oldest
first, each in its own bubble - "First the run checks that the problem still exists in today's
code...", "Running 5 checks to verify the change... 4 passed so far". Each message says what the
run is doing now and why, in terms of the feature's progress (understanding the item, specifying,
designing, implementing, building, testing, reviewing, closing), never tool names, file paths or
commands. Each bubble carries an infographic: the phase it belongs to, an icon for the kind of work
and, where there is something to count, a small count graphic (one mark per check, coloured by its
result). A failure or a stop looks visibly different from normal progress.

**Why this priority**: this is the item's main point - a view a person reads without knowing the
trace format.

**Independent Test**: replay a recorded run into the live page, open Narrative: bubbles appear in
order, the newest one is in view while the run works, a phase start, a build, the checks with their
count and the review are told in words, and a failed build shows as a failure bubble.

**Acceptance Scenarios**:

1. **Given** a live run, **When** the maintainer opens the Narrative view, **Then** the run is shown
   as bubbles in time order, each with a plain-language message and an infographic, and none of them
   shows a tool name, a file path or a command.
2. **Given** the Narrative view of a live run, **When** the run does something new, **Then** a new
   bubble appears (or the current one updates its count) and the view keeps to the newest bubble,
   unless the reader scrolled up; a "Latest" button brings it back.
3. **Given** the run builds and tests, **When** the checks run, **Then** a bubble says how many
   checks ran and how many passed or failed, and its graphic shows one mark per check.
4. **Given** a build or a check that failed and was not passed later, or a run that stopped,
   **Then** that bubble is drawn as a failure (its own colour and icon), distinct from normal
   progress; a failure a later attempt fixed is told as such and is not drawn as an open failure.
5. **Given** a finished run, **When** the maintainer opens it from the Runs page and chooses
   Narrative, **Then** the whole run is told the same way, without following a live end.

---

### User Story 2 - Read the narrative in one's own language (Priority: P1)

The Narrative view has a language control. The maintainer chooses the language the messages are
written in (English or Czech) and may switch at any time. A switch applies from the next message on:
bubbles already shown keep the language they were written in, also when they update later (a count
that grows). The choice is remembered with the app's settings and applies to every run - live or
finished - and after the app restarts; it is chosen once, not per run.

**Why this priority**: the maintainer's three decisions on the item bind this behaviour.

**Independent Test**: on a live run, switch the language while the run works: the earlier bubbles
stay in the old language, the bubbles that appear after the switch are in the new one; restart the
app and open another run: its narrative is in the chosen language.

**Acceptance Scenarios**:

1. **Given** the Narrative view showing English bubbles, **When** the maintainer switches to Czech,
   **Then** every bubble shown before the switch keeps its English text and every bubble that
   appears afterwards is in Czech.
2. **Given** a bubble shown in English before the switch whose count changes afterwards, **Then** it
   keeps telling its updated count in English.
3. **Given** Czech was chosen, **When** the app is restarted and another run (live or finished) is
   opened, **Then** its narrative is told in Czech and the control shows Czech.
4. **Given** the settings are still loading, **Then** no bubble is written until the chosen language
   is known (no bubble is written in a default language by mistake).

---

### Edge Cases

- A run with no events yet: the view says that the story appears as the run works.
- A triage run (no item): told in the same way (its phase is "sorting the Inbox").
- A usage limit pause, an interrupted and continued run, a turn that ended with an error: each is a
  bubble of its own (pause / continue / problem), not hidden.
- A failure that is part of measuring the problem or a negative control (not critical in the
  story): told as expected, not drawn as a failure of the run.
- A stored language the app does not know (a later version's file, a hand edit): the narrative uses
  English and the other settings are kept.
- The reader switches to another view and back: the bubbles and their languages are kept.
- The page is reloaded, opened anew, in another tab, browser or address of the app, or the app
  restarts: every bubble shown before keeps the language it was first shown in; only bubbles never
  shown take the language in effect. When the stored stamps cannot be read, the page tells with what
  it knows itself.
- Two pages show the same new bubble at the same moment in different languages (one page's setting
  not yet refreshed): each keeps what it showed; the server keeps the first stamp it received.
- The settings page, loaded before a switch, saves its form: the narrative's language stays (it is
  changed only by the view's control).

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The run dashboard MUST offer a view named "Narrative" in the row of views, directly
  after "Story", for live runs and for finished runs; its address parameter is `narrative`.
- **FR-002**: The Narrative view MUST show the run as a sequence of messages, oldest first, each in a
  separate bubble; consecutive steps of the same kind of work within one phase are told as one
  message that updates as the work goes on (counts grow, a running step completes).
- **FR-003**: Each message MUST be a short plain-language sentence (or two) that says what the run is
  doing or did and why, in terms of the feature's progress; it MUST NOT contain tool names, file
  paths, commands or the trace's label words.
- **FR-004**: Each bubble MUST carry an infographic: the phase (name and its position in the flow),
  an icon for the kind of work, and - for builds, checks, probes, edits, reviews and commits - a
  count graphic (one mark per counted step, coloured by its outcome, up to a cap with "+n" beyond).
- **FR-005**: A bubble whose work failed and was not resolved later, a stop, an error and a usage
  limit pause MUST be visibly different (colour and icon) from normal progress; a resolved or
  planned failure MUST NOT look like an open failure.
- **FR-006**: While the run is live the view MUST follow the newest bubble exactly as the Story view
  follows its end (stays at the end until the reader scrolls up; "Latest" returns), and for a
  finished run it MUST open at the start.
- **FR-007**: The view MUST have a language control offering English and Czech; the default is
  English.
- **FR-008**: Each message MUST be written in the language in effect when the app first showed it,
  and MUST keep that language when it updates later and whenever it is shown again (a reload,
  another tab, browser or address of the app, the Runs page, an app restart); a switch MUST affect
  only messages produced after it.
- **FR-009**: The chosen language MUST be stored in the app's settings (`settings.json`) and MUST
  apply to every run and after the app restarts; changing it MUST NOT change any other setting,
  and saving the settings page MUST NOT change it.
- **FR-010**: An unknown stored language value MUST be read as English without discarding the other
  settings.
- **FR-011**: The existing Story view MUST stay unchanged in content and behaviour.
- **FR-012**: The narrative MUST be produced from the run's story on the reader's computer, by rules
  that read only what the run did, never invent - no AI service and no network request is involved.
- **FR-013**: The app's tests MUST cover the new view: the views list (`run-views.test.ts`), the
  narrative rules (beside the `run-story` tests), the language switch (old bubbles unchanged, new
  ones in the new language), the stored setting and its persistence across a restart, and the e2e
  live-dashboard spec (the view on a replayed run, accessibility in both themes, the finished run).
- **FR-014**: Routine steps (reading, searching, to-do updates, other low-importance steps) MUST NOT start a bubble of their own except as the first work of a phase; between two pieces of work they join the current bubble.
- **FR-015**: The Narrative view has no search or filters; it shows the language control and the count of messages.

### Key Entities

- **Narrative message (beat)**: one bubble - its stable key, phase, kind of work, tone (progress /
  done / failure / warning / pause), whether it is still running, counts (total, passed, failed,
  running), and the time it began and ended; language-neutral.
- **Narrative language**: the language chosen in the settings (`en` or `cs`); each produced message
  is stamped with the language in effect when it was first produced.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: On the replayed recorded run of the e2e spec, the Narrative view tells every phase the
  run reached and its builds, checks and review in bubbles, with no tool name, path or command in
  any bubble text.
- **SC-002**: A new step of a live run shows in the Narrative view within 3 s of being written
  (as the Story view does, SC-003 of feature 415).
- **SC-003**: After a language switch, 100 % of the bubbles shown before it keep their text's
  language and 100 % of the bubbles produced after it are in the new language.
- **SC-004**: After an app restart the chosen language is in effect on the first run opened.
- **SC-005**: No serious or critical accessibility violation (WCAG 2.2 AA) on the Narrative view in
  either theme.

## Clarifications

### Session 2026-12-01

### Maintainer decisions

- The Narrative view's messages are written in a language the maintainer chooses in the app and may switch at any time - the maintainer wants to read the run's story in their own language (2026-11-30) - binding
- A language switch applies from the next message on; messages already shown are never re-translated - no retroactive translation is wanted (2026-11-30) - binding
- The chosen language is remembered in the app's settings and applies to every run, live or finished, and after a restart of the app - it is chosen once, not per run (2026-11-30) - binding

- Q: Which languages does the control offer? → A: English and Czech (the maintainer's language); the message rules keep one table per language so another can be added later (autonomous run: conservative)
- Q: How are the messages written - by an AI model or by rules? → A: by deterministic rules from the run's story in the browser, no AI and no network: free, instant, testable, never invents (autonomous run: conservative)
- Q: When is a message "produced" for the language stamp? → A: when the app first shows it, anywhere; the server keeps each run's stamps (the state folder, the stamp stored first wins), so a reload, another view, other runs in between, another tab, browser or address of the app, the Runs page and an app restart tell it in the language it was first shown in (the maintainer's decision: messages already shown are never re-translated - the first answers, "a page opened anew tells the run anew" and then "in this browser", narrowed the decision and were corrected after reviews 1 and 2); a bubble never shown takes the language in effect (autonomous run: item - decisions 2 and 3)
- Q: Are routine steps such as reading and searching the code told as bubbles of their own? → A: only when they are the first work of a phase ("it studies the code to understand how it works now"); reads, searches, to-do updates and other routine steps between two pieces of work join the current bubble and never start a new one, so the narrative stays short (autonomous run: recommended)
- Q: Does the Narrative view have the Story view's search and filters? → A: no - it is short by design; the reader who needs a step's details uses the Story view (autonomous run: conservative)

## Assumptions

- Assumption (autonomous run): the language is stored as a new settings field `narrativeLanguage`
  (`en` | `cs`, default `en`) and changed by a narrow settings update that touches only that field,
  so a change from the Narrative view never overwrites other settings.
- Assumption (autonomous run): the agent's own free-text messages (English, technical) are not
  quoted in the narrative; a stated decision is told as "a decision was made and recorded".
- The backlog app is a localhost developer tool; PRIVACY.md and the product's translations are not
  affected.
