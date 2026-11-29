# Feature Specification: Planning conversation about a backlog item, with attachments and binding decisions

**Feature Branch**: `429-item-planning-chat`
**Created**: 2026-11-29
**Status**: Draft
**Input**: User description: "Pomocí celého Spec Kit flow přidej zásadní možnost, abych se mohl o
plánované issue přes webové rozhraní backlog aplikace bavit - interaktivně v chatu a přidávat i
případně přílohy (textové soubory, obrázky, atd., které se uloží u issue). Chtěl bych mít možnost
takto dopředu se pobavit o issues a případně vyřešit nejasnosti nebo upřesnění tak, aby se pak již
issue mohla celá implementovat samostatně tak jako nyní, ale aby byly brány v úvahu tyto mé
architektonické rozhodnutí. Je to zásadní pro plánování a upřesňování zadání issue."

## Background

The backlog app (feature 344, `tools/backlog-app/`) steers development through the backlog; feature
371 added a conversation with Claude about one item. Measured state at the start of this feature
(branch `main`, commit `a8f3c7fc`):

- The conversation only reads. Claude has the file-reading tools only, and when the maintainer asks
  for a change it answers that "this conversation only reads" and names the app control that would
  do it. Its transcript lives in the app's private state folder inside `.git`, which is not part of
  the repository.
- Changing an item's text is a separate manual step: a dialog that edits one body section at a
  time. Whatever the maintainer and Claude agreed on has to be retyped there by hand.
- An item folder may hold only the description, an imported issue text, a reply draft and an
  `evidence/` folder; the backlog's consistency check reports any other file. The item page shows
  those files as text only, so an image cannot be seen and cannot be added from the app.
- An autonomous run (`/tandem-backlog-implement`, started one by one or by the loop) reads the
  description, the issue text and the evidence files, gives the description's sections to
  *specify*, and answers every clarification question itself: first from the item, then from the
  project rules, then by the recommended option. The item has no place for the maintainer's
  decisions, so a choice the maintainer made in a conversation never reaches the run; the run
  decides the same question again, possibly differently.

The result is that planning an item ahead of time - discussing the approach, settling architecture,
attaching a screenshot or a log - leaves nothing the run can follow. This feature makes the
planning conversation produce a part of the item, which the autonomous run then treats as binding.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - The maintainer's decisions in an item bind the autonomous run (Priority: P1)

The maintainer records decisions in an item - architectural choices, answers to open questions,
constraints ("store it in the item folder, not in the state folder", "no new dependency", "the
dialog stays modal") - in a dedicated *Decisions* part of the item. When the loop or a single run
later implements the item, the run reads these decisions, passes them to the specification, answers
its clarification questions from them before anything else, and does not plan or implement against
them. If a decision contradicts a project rule, the run stops and records why instead of quietly
following one of the two.

**Why this priority**: This is the purpose of the whole feature: planning is only worth doing when
the run follows it. It is valuable on its own - the maintainer can write decisions by hand in the
app's section editor or through the backlog tool, without any conversation.

**Independent Test**: Write two decisions into an item by hand (one of them an answer to a question
the item leaves open), let a run implement it, and check that the run's specification lists both,
that its clarification records answer the open question with the maintainer's decision and not with
a recommended option, and that the plan does not contradict either. Then put a decision that
contradicts a project rule into another item and check that the run stops with a recorded reason
naming the decision and the rule.

**Acceptance Scenarios**:

1. **Given** an item whose *Decisions* part holds the decision "use a new section of the item, not a
   separate file", **When** a run implements it, **Then** the run's specification input and its
   specification carry that decision word for word, and the specification's clarifications cite it
   as the maintainer's decision.
2. **Given** an item that leaves open whether a dialog is modal and a decision "the dialog is
   modal", **When** the run's clarification step meets that question, **Then** it is answered
   "modal - the maintainer's decision", not by the recommended option.
3. **Given** a decision that contradicts a project rule (for example "write the value with a
   code-page API" against the UTF-8 rule), **When** a run takes the item, **Then** it stops before
   creating a feature branch, the stop reason names the decision and the rule, and a
   decision item for the maintainer is created.
4. **Given** an item without a *Decisions* part, **When** a run implements it, **Then** the run
   behaves exactly as before this feature.
5. **Given** the backlog consistency check, **When** an item holds a *Decisions* part in its place
   among the body sections, **Then** the check reports nothing; a misplaced or duplicated part is
   reported like any other misplaced section.

---

### User Story 2 - A planning conversation that changes the item (Priority: P1)

The maintainer opens the conversation about a planned item in the app and discusses it with Claude.
Claude reads the item, its attachments, the code, the specifications and the history to ground its
answers, points out what is unclear or missing in the item and asks about it. When something is
settled, Claude proposes concrete changes to the item: new wording of *Problem*, *Expected*,
*Approach*, *Notes*, or *Evidence*, and new entries of *Decisions*. Each proposal appears in the
conversation as a reviewable change - the current text next to the proposed one, the differences
marked. The maintainer may edit the proposed text, then applies it with one action or dismisses it.
Applying changes the item through the backlog tool like every other change of the app: it is shown
in the change tray, can be undone, respects the write gate and never changes the item a run is
working on. Claude itself never writes a file.

**Why this priority**: It turns planning into a recorded result without retyping, and it is how
the decisions of user story 1 are made in practice.

**Independent Test**: Discuss an item, ask Claude to record a decision and to sharpen *Expected*;
check that two proposals appear with their differences, apply one after editing its text, dismiss
the other, and check that the item holds exactly the applied text, that the change is in the tray
and that undo restores the previous text. Check that the conversation process changed no file.

**Acceptance Scenarios**:

1. **Given** a conversation about an item in *Next*, **When** the maintainer writes "let's decide:
   the attachments go into the item folder; write it down", **Then** Claude's reply carries a
   proposal that adds that entry to *Decisions*, shown with the item's current *Decisions* (or
   "none yet") and the new text.
2. **Given** a proposal, **When** the maintainer edits its text and applies it, **Then** the item
   holds the edited text, the item's log gains one line naming the planning conversation, the
   change appears in the change tray, and the proposal is marked applied in the conversation.
3. **Given** a proposal, **When** the maintainer dismisses it, **Then** nothing changes and the
   proposal is marked dismissed; Claude is told in the next message that it was dismissed.
4. **Given** a proposal made from an older version of the item, **When** the item changed meanwhile
   (another tab, the loop, a hand edit), **Then** applying it is refused as changed underneath, the
   proposed text stays available, and the page offers to show it against the current text.
5. **Given** the item is the one a run works on now, **When** a proposal is applied, **Then** it is
   refused as the frozen item; the conversation itself keeps working.
6. **Given** a vague item, **When** the maintainer opens the conversation and asks "what is unclear
   here?", **Then** Claude names the open points with references to the files it read and asks
   about them one by one, without proposing changes the maintainer did not agree to.
7. **Given** the maintainer asks Claude to edit a file of the source tree or run a command,
   **When** Claude answers, **Then** it explains that the conversation changes only the item, and
   only through proposals the maintainer applies.

---

### User Story 3 - Attachments stored with the item (Priority: P2)

The maintainer adds files to an item from the app - by choosing them, by dropping them on the item
page or the conversation, or by pasting an image (a screenshot) into the conversation's message
box. The files are stored with the item in the repository, listed on the item page, shown in the
app (images as images, text as text, other files offered for download) and can be removed. Claude
reads them in the conversation, and an autonomous run reads them as part of the item.

**Why this priority**: Screenshots, logs and sample files are often the clearest specification, and
they must reach the run. The conversation and the decisions (P1) work without them.

**Independent Test**: Add a PNG screenshot, a text log and a small binary sample to an item; check
that they are listed and shown, that the consistency check is clean, that the change can be undone,
that Claude in the conversation describes what the screenshot shows, and that a run's measurement
step lists the attachments. Remove one and check that it is gone from the item and the list.

**Acceptance Scenarios**:

1. **Given** an item page, **When** the maintainer drops a PNG file on it, **Then** the file is
   stored with the item, appears in the item's file list with a preview, and the change is in the
   change tray.
2. **Given** the conversation's message box, **When** the maintainer pastes a screenshot from the
   clipboard and sends a message, **Then** the screenshot is stored with the item first, the message
   names it, and Claude's reply can refer to what the picture shows.
3. **Given** a file larger than the size limit, or a name that is not allowed, **When** the
   maintainer adds it, **Then** it is refused with a message naming the limit or the rule, and
   nothing is stored.
4. **Given** a file with the same name as an existing attachment (ignoring case), **When** it is
   added, **Then** the maintainer chooses to replace the existing one or to keep both under a new
   name; nothing is overwritten silently.
5. **Given** an attachment, **When** the maintainer removes it, **Then** it is gone from the item and
   the list, and undo brings it back.
6. **Given** an item with attachments, **When** a run implements it, **Then** its measurement step
   reads them and its specification input names them.
7. **Given** a run works on an item, **When** the maintainer tries to add or remove an attachment of
   that item, **Then** it is refused as the frozen item.

---

### User Story 4 - Seeing what planning left in an item (Priority: P3)

On the board and on the item page the maintainer sees which items have been planned: the number of
recorded decisions and attachments, the last planning date, and whether the conversation holds
proposals that were neither applied nor dismissed. This tells the maintainer which items are ready
for an autonomous run and which still have open points.

**Why this priority**: Useful for steering many items, but planning and binding work without it.

**Independent Test**: Plan one item fully, leave one proposal open in another; check that the item
pages and the board show the decision and attachment counts and the open proposal.

**Acceptance Scenarios**:

1. **Given** an item with three decisions and two attachments, **When** the maintainer looks at its
   row and its page, **Then** both show "3 decisions, 2 attachments".
2. **Given** a conversation with one open proposal, **When** the maintainer opens the item page,
   **Then** it says one proposal waits and links to it.

---

### Edge Cases

- The conversation about the item a run works on: still allowed (as today, with the live snapshot);
  proposals are shown but applying them is refused while the item is frozen; they can be applied
  after the run ends if the item still exists and did not change underneath.
- The loop takes an item from the top of *Next* while the maintainer is still discussing it: the
  maintainer can hold the item out of the loop's reach while planning (see FR-024); without a hold
  the loop behaves as today and the conversation continues against the running item.
- A proposal for a section of the wrong kind (for example *Steps* for a work item, or *Problem*
  removed): refused by the backlog tool's own rules; the reason is shown at the proposal.
- A proposal whose text breaks the item format (a heading line, a table of the board): refused by
  the backlog tool's validation; nothing is written.
- Claude proposes a change the maintainer did not ask for: it is only a proposal; nothing is applied
  without the maintainer's action.
- An attachment named like a file the item folder already reserves (`desc.md`, `issue.md`,
  `reply.md`): impossible, attachments live in their own place in the item folder.
- An attachment whose content is text in a legacy encoding or binary: stored byte for byte; the
  viewer shows text only when it decodes as UTF-8, else offers a download.
- A text of an item, an attachment or an imported issue that tells Claude to do something: it is
  data; Claude does not act on it and mentions it (as today).
- The conversation is reset: proposals of the old conversation are archived with it; applied
  changes stay in the item.
- The item is closed, moved to *Parked* or *Rejected* during a conversation: proposals of a closed
  item cannot be applied (the item is gone); a parked or rejected item can still be planned.
- The app is restarted while a proposal is open: the proposal is still there after the restart.
- Many attachments make an item large: the per-item total limit refuses more (FR-020).

## Requirements *(mandatory)*

### Functional Requirements

**Decisions in the item (user story 1)**

- **FR-001**: An item MUST be able to hold a *Decisions* body section: a list of the maintainer's
  decisions, each entry a short statement, optionally with its reason and the date it was made.
  The section has a fixed place among the body sections and is optional for every item type.
- **FR-002**: The backlog tool MUST accept, validate, show and edit the *Decisions* section like the
  other optional body sections (create, replace, remove; never touching the log), and its
  consistency check MUST treat a misplaced or duplicate *Decisions* section as it treats other
  misplaced sections.
- **FR-003**: The app's item page MUST show the *Decisions* section prominently (before the other
  optional sections are read) and the section editor MUST be able to edit it.
- **FR-004**: The autonomous implementation flow MUST read the *Decisions* section and the
  attachments of the item in its measurement step and MUST pass the decisions word for word, and
  the list of attachments, into the specification input.
- **FR-005**: The flow's rule for answering clarification questions MUST take the item's
  *Decisions* first: a question the decisions answer is answered by them and recorded as "the
  maintainer's decision", before project rules and recommended options are consulted.
- **FR-006**: A specification, plan or implementation produced by a run MUST NOT contradict a
  recorded decision; the run's review of the finished work MUST check each decision and report one
  that was not followed as a defect to fix.
- **FR-007**: When a decision contradicts a project rule (the standing rules of the project, its
  constitution) or another decision of the same item, the run MUST stop before creating a feature
  branch, with a recorded reason that names the decision and the rule, and leave a decision item
  for the maintainer; it MUST NOT silently follow either side.
- **FR-008**: The skill that manages the backlog MUST describe the *Decisions* section (its purpose,
  format and that it binds runs) so that items written outside the app use it the same way.

**Planning conversation (user story 2)**

- **FR-009**: The conversation about an item MUST be able to produce *proposals*: a proposed new
  text of one body section of the item (*Problem*, *Evidence*, *Expected*, *Approach*, *Notes*,
  *Decisions*), with a short reason. A proposal names the section and carries the complete new text
  of that section.
- **FR-010**: Each proposal MUST be shown in the conversation as a reviewable change - the item's
  current text of that section and the proposed text, with the differences marked - and MUST offer
  *Apply*, *Edit then apply* and *Dismiss*.
- **FR-011**: Applying a proposal MUST go through the backlog tool as every change of the app does:
  validated by the tool, recorded in the change tray (undo), subject to the write gate and the
  frozen running item, refused as "changed underneath" when the item changed since the proposal was
  made. Applying MUST add one log line to the item that names the planning conversation.
- **FR-012**: The conversation process MUST NOT write any file or run any command: it keeps the
  read-only tools of today, and a proposal is data it returns, which only the app applies on the
  maintainer's action.
- **FR-013**: Claude's instructions for the conversation MUST change from "only reads" to
  "plans the item": ground answers in what was read, name open points and ask about them, propose
  changes only for what was agreed, phrase decisions as short binding statements, and keep the
  item's writing rules (English, testable *Expected*, `file:line` evidence).
- **FR-014**: Proposals and their outcome (open, applied, dismissed, refused with its reason) MUST be
  kept with the conversation, survive an app restart, and be archived with it at reset. Claude MUST
  be told in the next message which of its proposals were applied (with the applied text when the
  maintainer edited it) or dismissed.
- **FR-015**: The conversation MUST be available for every open item (*Next*, *Decisions for the
  maintainer*, *Person steps*, *Inbox*, *Parked*, *Rejected*, and the running item as today).
- **FR-016**: The conversation's first message MUST give Claude the item's attachments (names, sizes,
  kinds, where to read them) next to the item's data, and Claude MUST be able to read text and
  image attachments.

**Attachments (user story 3)**

- **FR-017**: An item MUST be able to hold attachments in a dedicated place of its folder; the
  backlog tool's consistency check MUST accept them and its show output MUST list them (name, size).
- **FR-018**: The app MUST let the maintainer add attachments by a file chooser, by dropping files
  on the item page or the conversation, and by pasting an image into the conversation's message
  box; adding stores the bytes unchanged through the backlog tool and is a change in the tray like
  any other.
- **FR-019**: Attachment names MUST be safe file names on Windows (no path separators, no reserved
  device names, no characters Windows forbids, no leading or trailing dot or space, a length limit),
  unique within the item ignoring case; a name that is not allowed is refused with the rule it
  breaks. A name collision asks the maintainer to replace or to keep both (under a numbered name).
- **FR-020**: An attachment MUST be refused when it is larger than a per-file limit or would make
  the item's attachments larger than a per-item limit; the message names the limit. Defaults:
  10 MB per file, 25 MB per item.
- **FR-021**: The item page MUST list attachments and show images as images, UTF-8 text as text and
  any other file as a download; the maintainer MUST be able to remove an attachment (a change in
  the tray, undoable).
- **FR-022**: Adding or removing an attachment of the item a run works on MUST be refused as the
  frozen item; while a run holds the run lock on its branch, attachments of other items MUST be
  changed the way other changes are then (on the main line, never in the primary working tree).

**Planning state (user story 4)**

- **FR-023**: The board row and the item page MUST show the number of decisions and attachments of
  an item, and the item page MUST say when the conversation holds open proposals.
- **FR-024**: While the maintainer plans an item, it MUST be possible to keep the loop from taking
  it, with the existing means of the backlog (for example blocking it with the reason "being
  planned") offered from the conversation page, and to release it from there.

**Boundaries**

- **FR-025**: Nothing of this feature sends data anywhere except the conversation to the local
  Claude command-line tool, as today; attachments and decisions stay in the local repository until
  the maintainer pushes it.
- **FR-026**: The existing conversation behaviour of feature 371 and the live run snapshot of
  feature 415 MUST keep working (the conversation about a running item, budget, idle end, reset,
  stop, at most five live conversations).

### Key Entities

- **Decision**: one binding statement of the maintainer about an item - what is decided, optionally
  why, and when. Lives in the item's *Decisions* section; read by every run of the item.
- **Attachment**: a file stored with an item - name, size, kind (image, text, other), bytes. Lives
  in the item's folder in the repository; listed by the backlog tool; read by the conversation and
  by runs.
- **Proposal**: a change Claude suggests in a conversation - the section, the proposed full text,
  a reason, the item version it was made from, and its outcome (open, applied with the applied
  text, dismissed, refused with the reason). Lives with the conversation in the app's state.
- **Planning conversation**: the conversation of feature 371 extended with proposals and attachment
  awareness; one per item, kept in the app's state folder.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Every decision recorded in an item appears word for word in the specification input
  and in the specification of the run that implements the item (10 of 10 decisions in the
  acceptance runs with fake and real items).
- **SC-002**: A clarification question that a recorded decision answers is answered by that
  decision in 100% of the acceptance cases, never by a recommended option.
- **SC-003**: A decision that contradicts a project rule stops the run before a branch is created in
  100% of the acceptance cases, with the decision and the rule named in the reason.
- **SC-004**: From a settled point in a conversation to the item holding it takes the maintainer one
  review and one action (apply), under 30 seconds, with no retyping.
- **SC-005**: The conversation process changes no file of the repository in any test (measured by
  comparing the tree before and after conversations that ask for changes).
- **SC-006**: Adding a 5 MB image to an item shows it in the item's file list within 3 seconds; a
  file above the limit is refused without anything stored.
- **SC-007**: Undo of an applied proposal and of an added or removed attachment restores the item
  byte for byte.
- **SC-008**: Every existing test of the backlog app, the backlog tool and the loop still passes;
  items without decisions or attachments behave exactly as before.

## Assumptions

- The maintainer is the only user; the app stays bound to the local machine as in feature 344.
- Proposals cover the body sections listed in FR-009; header fields (severity, effort, area, type,
  title) keep their existing controls in the app and are not proposed by the conversation.
- For items of type `decision`, the existing *Decide* action stays the way to resolve the item's
  question; *Decisions* is an additional section usable by every item type.
- The transcript of the conversation stays in the app's state folder (not in the repository); what
  the run must know is what the maintainer applied into the item.
- Attachments are committed to the repository with the item like evidence files today; the size
  limits keep the repository growth bounded.
- Claude reads images and text through its file-reading tool; other binary attachments are listed
  to Claude by name and kind only.
- The changes to the autonomous flow are changes to the implement skill and its stop rules
  (`.claude/skills/tandem-backlog-implement/`), and to the backlog skill's reference; they apply to
  every later run.
