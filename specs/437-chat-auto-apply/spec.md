# Feature Specification: Item chat - an Auto-apply mode that applies Claude's proposals without review cards

**Feature Branch**: `437-chat-auto-apply`
**Created**: 2026-12-01
**Status**: Draft
**Input**: User description: "Backlog item item-chat-an-auto-apply-mode-that-applies-claude-s-proposals - implement exactly what it describes (Item chat: an Auto-apply mode that applies Claude's proposals without review cards)." From backlog item item-chat-an-auto-apply-mode-that-applies-claude-s-proposals.

## Clarifications

### Maintainer decisions

- None - the item has no `## Decisions` section.

### Session 2026-12-01

- Q: What is the built-in value of the stored default before the maintainer sets it? → A: Off - with it off the app behaves as today; the maintainer turns it on once in the settings (the item: "for example ON" is the maintainer's choice) (autonomous run: conservative)
- Q: Where does the automatic apply run - on the server when the reply ends, or in the open page? → A: On the server, when the turn ends; it then happens once for several tabs and also with the page closed (autonomous run: recommended)
- Q: Are proposals to the item's *Decisions* section auto-applied like the other sections? → A: Yes - the item's own example is "Auto-applied: Change a section - Decisions"; the switch is the maintainer's consent, Claude's instructions keep that a decision is proposed only for a point the maintainer settled in their own words, and every change is in the tray with Undo (autonomous run: item)
- Q: Which mode decides when the mode is switched while a reply is written? → A: Auto-apply happens only when it is on both when the message is sent (what Claude was told) and when the reply ends; otherwise the proposals stay cards with the reason - "Auto-apply was off when the message was sent", or "Auto-apply was turned off before the reply ended" (told to Claude, which was told the mode was on; review 437, S2) (autonomous run: conservative)
- Q: May the automatic apply replace the *Decisions* section when that drops or rewords a decision the item holds? → A: No - such a replacement waits for the maintainer as a card with the reason; appends, and replacements that keep every current line, are applied (CLAUDE.md standing rule 429; review 437, M1) (autonomous run: rule)
- Q: What if the item could not be read when the message was sent (no record of what Claude saw)? → A: The reply's proposals are not applied automatically - nothing would guard a section changed meanwhile; they wait with the reason (review 437, M2) (autonomous run: conservative)
- Q: Does an auto-applied proposal stay a collapsed line after a reload or a restart? → A: Yes - the proposal records that it was applied automatically, so every view of the conversation shows the collapsed line (autonomous run: recommended)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Agreed changes are saved as the conversation goes (Priority: P1)

The maintainer plans an item in the backlog app's item chat (features 371, 429). They want to talk,
not to review every proposed text: with *Auto-apply* on, each valid proposal of Claude's finished
reply (a section change, field changes, a new Inbox item) is applied to the backlog at once, through
the same path as the *Apply* button - the backlog tool, the change tray with Undo, the write gate and
the frozen-item check. The conversation then shows each applied proposal as one short line, for
example "Auto-applied: Change a section - Decisions", which can be expanded to see what changed.
Several proposals of one reply are applied one after another in the order of the reply.

**Why this priority**: it is the item's main point - fewer clicks and a readable conversation.

**Independent Test**: switch *Auto-apply* on in a conversation, send a message whose reply carries a
section proposal, a fields proposal and a new-item proposal: the item's file holds the section and
the fields, the new item is in the Inbox, the tray lists three changes, and the conversation shows
three collapsed "Auto-applied" lines that expand to the diff.

**Acceptance Scenarios**:

1. **Given** *Auto-apply* is on, **When** a reply with a valid section proposal ends, **Then** the
   section is changed in the item without any click, a tray entry with Undo exists, and the
   conversation shows "Auto-applied: Change a section - <section>" collapsed.
2. **Given** the collapsed line, **When** the maintainer expands it, **Then** the same diff an applied
   card shows today (what the section held when Claude proposed it against the new text) is shown;
   collapsing hides it again.
3. **Given** *Auto-apply* is on, **When** a reply carries a section, a fields and a new-item proposal,
   **Then** all three are applied, in the order of the reply, and the new item is created in the Inbox
   related to the planned item.
4. **Given** an auto-applied change, **When** the maintainer presses Undo in the change tray, **Then**
   the item is as it was before the change.

---

### User Story 2 - What cannot be applied automatically is shown, never applied silently (Priority: P1)

A proposal that cannot be applied automatically stays a full card with its buttons (*Apply*, *Edit
then apply*, *Dismiss*) and a visible reason why it was not applied. This covers: a refusal of the
backlog tool (for example the same decision already in the section), a stale proposal (the item
changed since Claude read it - nothing is written over a changed section), an invalid block, an item
that is frozen because a run works on it, and a closed write gate.

**Why this priority**: auto-apply must never overwrite the maintainer's text or hide a failure; it is
the safety half of the main point.

**Independent Test**: with *Auto-apply* on, change the item's *Expected* by hand while Claude writes a
reply that replaces *Expected*: the reply's proposal stays a card reading "Not applied automatically:
the item changed since Claude read it", and *Expected* keeps the hand-written text.

**Acceptance Scenarios**:

1. **Given** *Auto-apply* is on and the item's section changed after the message was sent, **When**
   the reply ends with a replacement of that section, **Then** nothing is written, and the card stays
   open with the reason; *Apply* on it then shows today's "The item changed" alert with *Apply over
   the current text*.
2. **Given** *Auto-apply* is on, **When** the tool refuses a proposal (for example an append that the
   section already holds), **Then** the card shows the state *refused*, the tool's reason and the
   buttons.
3. **Given** *Auto-apply* is on and a run works on the item, **When** a reply ends with a section
   proposal, **Then** it stays a card with the reason that the item is frozen; a new-item proposal of
   the same reply is still applied (it does not change the frozen item).
4. **Given** *Auto-apply* is on, **When** a reply carries an invalid block, **Then** it is shown as
   today (state "not a valid proposal", the block's text and why) and nothing is applied for it.
5. **Given** *Auto-apply* is on, **When** a reply is stopped by the maintainer or fails, **Then** its
   proposals are not applied automatically; they stay cards with the reason that the reply did not
   finish.

---

### User Story 3 - The mode is a stored default and a switch of the conversation (Priority: P2)

The settings page has a stored default "Apply Claude's proposals automatically" that the maintainer
sets once. Each conversation shows an *Auto-apply* switch next to the composer; it starts at the
stored default and can be toggled for the open conversation without changing the default. A new
conversation (*New conversation*) starts at the stored default again. With the switch off, everything
behaves as today.

**Why this priority**: the mode must be reachable and reversible; the default saves the maintainer
from switching it in every conversation.

**Independent Test**: set the default on in the settings and save; reload: the default reads back on;
a conversation shows its switch on; toggling it off there leaves the stored default on.

**Acceptance Scenarios**:

1. **Given** the settings page, **When** the maintainer turns the default on and saves, **Then** the
   stored settings read back with it on after a reload, and every conversation without its own choice
   shows *Auto-apply* on.
2. **Given** a conversation, **When** the maintainer toggles *Auto-apply*, **Then** the choice holds for
   that conversation (also after a reload of the page and a restart of the app) and the stored
   default is unchanged.
3. **Given** *Auto-apply* off, **When** a reply with proposals ends, **Then** each proposal is an open
   card with *Apply* / *Edit then apply* / *Dismiss*, exactly as before this feature.

---

### User Story 4 - Texts and Claude know the mode (Priority: P2)

The conversation's texts that say "nothing changes until you apply one" (the empty-state text, the
note under the composer) say what the mode in use does, and Claude is told which mode is active, so
that it proposes only what the maintainer agreed when its proposals are applied at once.

**Why this priority**: a text promising the opposite of what happens misleads the maintainer; Claude
must know its proposals are applied without review.

**Independent Test**: with the switch on, the empty-state and the note speak of proposals applied
automatically with Undo in the tray; with it off they say nothing changes until a proposal is applied;
the message sent to Claude names the active mode.

**Acceptance Scenarios**:

1. **Given** *Auto-apply* on (off), **When** the conversation is empty, **Then** the empty-state text
   says proposals are applied automatically and can be undone in the change tray (nothing changes
   until the maintainer applies one).
2. **Given** a first message, **Then** Claude's message states the active mode; **Given** the mode
   changed since the last message, **Then** the next message states the new mode.
3. **Given** auto-applied and not-applied proposals of a reply, **When** the maintainer sends the next
   message, **Then** the outcomes told to Claude say which were applied automatically and which wait
   for the maintainer, with the reason.

---

### Edge Cases

- The maintainer applies or dismisses a card by hand while the automatic apply of the same reply
  runs: one apply per proposal at a time (the existing guard); the automatic apply skips a proposal
  the maintainer already decided.
- The maintainer sends the next message while automatic applies of the previous reply still run: the
  message waits for them, so the outcomes told to Claude are complete.
- The conversation is reset while automatic applies run: the old conversation is archived; nothing
  is written back into the new one (as for a manual apply, review 429).
- The app stops while a proposal waits for its automatic apply: after the restart it is an open card
  with the reason that the app stopped during the automatic apply; it is never applied later on
  its own.
- The mode is switched on while a reply is written: Claude was told the review mode, so that reply's
  proposals stay cards with the reason "Auto-apply was off when the message was sent". Switched off
  while a reply is written: nothing is applied automatically; the cards say "Auto-apply was turned
  off before the reply ended" and Claude is told so.
- A replacement of *Decisions* that would drop or reword a decision the item holds: never applied
  automatically; a card with the reason.
- The item could not be read when the message was sent: nothing of that reply is applied
  automatically.
- The same decision proposed in two replies: the second is refused by the existing duplicate check
  and stays a card with the reason.
- A proposal against a field changed by hand since the message was sent: stale, stays a card.
- Several tabs on one conversation: the server applies once; every tab shows the result.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The stored app settings MUST hold a default for automatic applying of chat proposals,
  editable on the settings page, read back after a reload and a restart. Its built-in value is off.
- **FR-002**: Each conversation MUST offer an *Auto-apply* switch whose value is the conversation's own
  choice when one was made, else the stored default; toggling it MUST store the conversation's choice
  only (kept over a page reload and an app restart) and MUST NOT change the default. A new
  conversation (reset) has no own choice.
- **FR-003**: When a reply ends normally while *Auto-apply* is on - and it was on when the message was
  sent - every valid proposal of that reply MUST be applied automatically, one after another in the
  reply's order, through the same server path as the *Apply* button (backlog tool, change tray with
  Undo, write gate, frozen-item check, duplicate-append check, staleness check without force).
- **FR-004**: An automatic apply MUST NOT force over a stale section or field: a stale proposal stays
  open and is marked with the reason. It MUST NOT apply a proposal of a reply that was stopped or
  failed, nor one already decided by the maintainer.
- **FR-005**: Every proposal the automatic apply could not apply MUST keep its card, buttons and state
  (open, refused or invalid) and MUST show a visible reason: tool refusal, stale, frozen item, closed
  gate, reply not finished, mode off when the message was sent, or the app stopped first.
- **FR-006**: An automatically applied proposal MUST be shown as one collapsed line naming that it was
  auto-applied, its kind and its target (section name, field names, or the created item), expandable
  to the diff of an applied card; a proposal waiting for its automatic apply is shown as a short line
  saying so.
- **FR-007**: With *Auto-apply* off, recording, showing, applying, editing and dismissing proposals
  MUST behave exactly as before this feature - with one deliberate exception (review 437, round 3):
  a dismissal while an apply of the same proposal is running is refused (`busy`) instead of being
  accepted and then written over.
- **FR-008**: The empty-state text and the note under the composer MUST describe the mode in use; the
  instructions Claude gets (its prompt) MUST describe both modes, and the messages MUST tell Claude the
  active mode at the first message and whenever it changed.
- **FR-009**: The outcomes told to Claude with the next message MUST say which proposals were applied
  automatically and which were not, with the reason.
- **FR-010**: A message sent while automatic applies of the previous reply still run MUST wait for
  them before its outcomes are taken.
- **FR-011**: The app MUST NOT apply anything automatically after a restart: a proposal left waiting
  becomes an open card with the reason.
- **FR-012**: Server tests MUST cover an auto-applied section, fields and new-item proposal, a stale
  and a refused proposal falling back, Undo of an auto-applied change from the tray, the mode at
  send/end, and the default stored and read back; end-to-end tests MUST cover the switch, the
  collapsed line and its expansion, a fallback card with its reason, Undo from the tray and the
  default in the settings.

### Key Entities

- **Settings**: gains the default of automatic applying for chat proposals (off when never set).
- **Conversation**: gains its own *Auto-apply* choice (none, on, off) and the mode last told to Claude.
- **Proposal**: gains the record of its automatic apply - waiting, applied, or not applied with the
  reason, and when.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: With *Auto-apply* on, a reply carrying three valid proposals changes the item and the
  Inbox with zero clicks, and the conversation shows three one-line entries instead of three cards.
- **SC-002**: In 100% of the covered fallback cases (stale, refused, invalid, frozen, gate closed,
  reply not finished) nothing is written over the item and a reason is visible on the card.
- **SC-003**: Every auto-applied change can be taken back with one Undo in the change tray.
- **SC-004**: With *Auto-apply* off, every existing test of the conversation and its proposals passes
  unchanged.

## Assumptions

- The choices of the run are under *Clarifications* (default off, server-side apply, *Decisions*
  included, mode at send and at end, the collapsed line kept).
- The automatic apply pins the revision of the item it has just checked (staleness, duplicate
  append, *Decisions* kept): a hand edit saved before its write refuses it (review 437, round 2).
  The card's own *Apply* keeps 429's behaviour (no revision base; the maintainer sees the card).
