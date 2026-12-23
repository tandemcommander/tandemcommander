# Feature Specification: Probe captures never show the maintainer's screen

**Feature Branch**: `543-probe-capture-privacy`
**Created**: 2026-12-23
**Status**: Draft
**Input**: From backlog item `probe-captures-committed-by-earlier-features-may-show-the`. Title: Probe captures committed by earlier features may show the maintainer's screen.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Nothing private in the committed captures (Priority: P1)

The maintainer publishes the repository. Every picture an agent's probe committed shows the program under test and
nothing of the maintainer's own desktop, windows or private folders.

**Why this priority**: the pictures are public; this is the defect of the item.

**Independent Test**: list every image of the tree, look at each distinct one, and run the image check.

**Acceptance Scenarios**:

1. **Given** the tree of the feature, **When** all images are checked, **Then** no agent-made capture shows a part of the real screen (wallpaper, another window, the area behind a window).
2. **Given** a capture that showed the maintainer's own folder names (project folders, the desktop, recent pictures), **When** it is opened, **Then** those areas are flat grey and the part the feature documented is still there.
3. **Given** a picture the maintainer attached to an item, **When** the feature is done, **Then** the picture is unchanged and is listed for the maintainer's decision.

---

### User Story 2 - A new probe cannot repeat it (Priority: P1)

An agent writing a probe takes a picture through one shared helper. Whatever the window did not paint is grey in the
picture, never the maintainer's screen.

**Why this priority**: without it the next probe leaks again (511 and 512 did, one day apart).

**Independent Test**: on the hidden desktop, capture a test window that paints nothing, through each way of the helper.

**Acceptance Scenarios**:

1. **Given** a window with a title bar and a client area it never paints, **When** it is captured by the helper, **Then** the title bar, the borders and the client area hold no colour of the real screen.
2. **Given** a window that grew after it was captured once, **When** it is captured again, **Then** the new area holds no colour of the real screen.
3. **Given** a window that paints itself, **When** it is captured, **Then** its content is in the picture unchanged.
4. **Given** a new script that takes pictures without the helper, **When** the build runs, **Then** the build stops and names the script, the line and the helper.

---

### User Story 3 - The old probes that leaked are safe to run again (Priority: P2)

The probes that read the screen or a window's surface are run again as regression checks; their next pictures are safe.

**Independent Test**: list the scripts that read the screen or a window surface; each goes through the helper.

**Acceptance Scenarios**:

1. **Given** the probe of feature 511, **When** it captures its dialog, **Then** the frame and unpainted parts are grey.
2. **Given** the probes that copied the screen (071, 081), **When** they take a picture, **Then** only the window's own content is read.

---

### User Story 4 - The maintainer decides about the published history (Priority: P2)

The maintainer gets a decision with the exact list of what is already public, what each choice costs, and a recommendation.

**Independent Test**: read the decision item; every published leaking picture is counted there.

**Acceptance Scenarios**:

1. **Given** the feature is done, **When** the maintainer opens the backlog, **Then** a decision item names the published pictures, the branches that hold unpublished ones, the options and their consequences.

### Edge Cases

- A window that is hung or does not repaint in time: no picture is taken; the caller is told.
- A popup menu or another window without a title bar: no part of it is masked, unpainted parts are still grey.
- A child control: only its own area is captured, the rules are those of its top-level window.
- A capture that must not cause a repaint (a painting check): the helper prepares the window once, before the scenario.
- A picture made of other pictures (contact sheet) that holds a leaking one: checked like any picture.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Every image in the tree and in the history MUST be checked for content of the real screen, and the result recorded with the number of images and the method.
- **FR-002**: Every agent-made capture in the tree that shows the real screen or the maintainer's private folder or file names MUST have those areas replaced by flat grey (or be removed).
- **FR-003**: Pictures attached by the maintainer MUST stay byte-identical and MUST be listed for the maintainer when they show private names.
- **FR-004**: One shared capture helper under `tools/` MUST produce pictures in which any pixel the window did not paint is flat grey, also after the window grew, for windows with and without a title bar.
- **FR-005**: The helper MUST refuse (no picture) when it cannot guarantee FR-004.
- **FR-006**: The probes that read the screen or a window's surface MUST use the helper or its masking.
- **FR-007**: The build MUST fail when a script outside the recorded list of old scripts takes a picture without the helper, and MUST fail when a recorded script gains such a call.
- **FR-008**: The rule for new probes MUST be written where agents read it (`CLAUDE.md`, the implement skill).
- **FR-009**: The published pictures MUST be reported to the maintainer as a decision; the feature MUST NOT rewrite history, delete a branch or push.
- **FR-010**: The picture check MUST be repeatable by a command on given files.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: 0 agent-made captures in the tree show the real screen or the private names found by the review.
- **SC-002**: A test window that paints nothing gives exactly 1 colour in its client area through every way of the helper (before: about 59,800).
- **SC-003**: 0 scripts read the screen or a window surface outside the helper, except recorded calls that copy no picture (font measurements, single marker pixels the probe itself set).
- **SC-004**: A script added with a forbidden call is refused by the build in every tried form.
- **SC-005**: The decision item lists 100 % of the published leaking pictures found.

## Clarifications

### Maintainer decisions

- "This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants the item finished whole (2026-12-23)" - binding
- "Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, each different and recorded in `fix-log.md`, and ten review rounds with MUST findings (a stop for no progress only when three reviews in a row repeat the same MUST finding unchanged) - more rounds of testing are allowed so that the item closes successfully (2026-12-23)" - binding

### Session 2026-12-23

- Q: Is capturing with `PrintWindow` alone enough, as the item says? → A: No; measured, an unpainted client area leaks through it too. The helper paints the surface grey first (autonomous run: conservative, over-hiding).
- Q: Do captures of the program's own window with the maintainer's real folders belong here? → A: Yes, they are the maintainer's screen content; masked like the rest (autonomous run: item *Expected*, redaction rule "security over readability").
- Q: Are the maintainer's own attachments masked? → A: No; they were given on purpose. Listed in the decision (autonomous run: conservative).
- Q: Is the published history rewritten? → A: The maintainer decides (autonomous run: item *Expected*).
- Q: Must the roughly 40 old probes that use only `PrintWindow` be converted? → A: No; their committed pictures were checked, they are recorded in a list that can only shrink (autonomous run: conservative).

## Assumptions

- Assumption (autonomous run): software names in shell menus, drive letters, free space and the fixture paths under the user's temporary folder are product content and stay (512 reported the shell menus to the maintainer already).
- Assumption (autonomous run): texts of result logs are outside this item; a search found none of the private photo paths in them.
- The program itself is not changed.
