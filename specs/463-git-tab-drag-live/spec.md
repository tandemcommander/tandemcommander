# Feature Specification: Git Client — a dragged tab follows the mouse, the neighbours slide, the tabs glide into place

**Feature Branch**: `463-git-tab-drag-live`
**Created**: 2026-12-11
**Status**: Draft
**Input**: User description (the maintainer, in Czech): "Moving tabs in the Git Client works, but it is not pleasant to use, because while dragging with the mouse nothing happens, it is visually static and the tab then just jumps. Implement an extension so that the drag and drop of a tab is interactive, animated, exactly the same as the drag and drop of tabs in the main file panel of Tandem Commander. Try and test everything in detail." From backlog item git-client-tab-drag-live-animation.

## How to read this specification

- **What it is.** A change of how the Git Client window's tab strip (features 449, 452, 459,
  462) shows a drag of a repository tab. Feature 462 added the drag itself: a repository tab
  pressed and moved further than the system's drag distance is dragged, the order changes once
  on release, Esc / losing the mouse cancel it, the *New Tab* page is never dragged or passed.
- **What was measured on the build before (probe463, 11 FAIL rows).** The dragged tab is not
  drawn where the pointer is: after a 40 px move it is painted where it was; the other tabs jump
  to their new places at once (no frames between); on release or Esc nothing glides; the landing
  place needs the pointer past the middle of the neighbour, much further than in the main
  window's panel tab strip.
- **The model** is the panel tab strip of the main window (features 404 and 413): the dragged tab
  follows the pointer horizontally and is drawn on top; a tab it passes slides to its new place
  with a 150 ms ease-out; on release the dragged tab glides from where it was drawn into its
  place, on a cancel all tabs glide back; Esc is read during the drag; a new press ends a glide at
  once; with the Windows animation effects off nothing glides; a neighbour gives way once the
  dragged tab has moved over it by the neighbour's width (the dragged tab's left reaches the left
  of the place the neighbour would leave), so both ends of the strip are reachable.
- **What does not change.** Which tabs can be dragged (repository tabs only; never the *New Tab*
  page, never past it or "+"); the drag distance; the order after a drop and its saving; the drop
  activating the tab; a drop at the tab's own place being a click; Esc, `WM_CANCELMODE` and a lost
  capture cancelling; the keyboard moves (Ctrl+Shift+PgUp / PgDn, not animated, as in the panel
  strip); the look of the strip when nothing is dragged; no new UI strings.

## Clarifications

### Session 2026-12-11

### Maintainer decisions

The item has no `## Decisions` section; none.

- Q: Where may the dragged tab be drawn? → A: horizontally only (no tear-off, the y of the pointer is ignored), with its left between the strip's left end and the place where its right edge meets the *New Tab* page (or "+" when there is no page) (autonomous run: item - Expected "clamped to the run of repository tabs, never over the New Tab page or +")
- Q: When does a neighbour give way, given the Git tabs have different widths (the panel strip's tabs are equal)? → A: the panel strip's rule generalised: moving right, the neighbour gives way once the dragged tab's left reaches the left of the place the dragged tab would take after it (its right edge reaches the neighbour's right edge); moving left, once the dragged tab's left reaches the neighbour's left; the direction is taken from the dragged tab's own starting place. With equal widths it is exactly the panel strip's `SalTabDragSlot`; both ends are reachable; the slot depends only on the dragged tab's left, so it never flips back and forth at a still pointer (autonomous run: rule - the item asks for "exactly like the panel strip"; 413 made both ends reachable)
- Q: How is the dragged tab drawn? → A: on top of every other tab, with the look it has now while dragged (the active tab keeps the active look, another tab the hover fill), filled opaque so the tabs under it do not show through; the separators between tabs are hidden while tabs move (as the panel strip) (autonomous run: item + rule of the panel strip)
- Q: How long and with which curve do the tabs slide and glide? → A: 150 ms, ease-out `1 - (1 - t)^3`, timer every 16 ms - the panel strip's values (`TABSTRIP_ANIM_MS`, `SalTabEaseOut`) (autonomous run: item)
- Q: What is "animation effects off"? → A: the Windows setting *Animation effects* (`SPI_GETCLIENTAREAANIMATION` FALSE), read when a move starts, as the panel strip does; then every tab is placed at once, the dragged tab still follows the pointer (autonomous run: item)
- Q: Does a keyboard move (Ctrl+Shift+PgUp / PgDn) or a tab opened / closed / restored during a glide animate? → A: no - only the drag animates (as the panel strip); a change of the tabs during a drag cancels the drag without a move (462) and ends any glide at once (autonomous run: conservative)
- Q: Does a press during a glide wait for it? → A: no - a new press ends the glide at once and acts on the tabs at their places (the panel strip, 404) (autonomous run: item, model)
- Q: Do the tab tooltips appear while a tab is dragged or tabs glide? → A: no - they are off from the start of a drag until it ends (the panel strip hides its tooltip at the drag's start); the strip's window text keeps naming the tabs in the order shown (462, a screen reader's name of the strip) (autonomous run: item, model)
- Q: Is Esc only the window's Esc command (462) or also read during the drag? → A: both: the window's Esc command (462) and, like the panel strip, the Esc key read by the drag's timer, so Esc cancels also when another window of the program has the keyboard (autonomous run: item - "Esc read with GetAsyncKeyState")

## User Scenarios & Testing *(mandatory)*

### User Story 1 — The dragged tab follows the mouse (Priority: P1)

The user presses a repository tab in the Git Client and moves the mouse sideways. The tab moves
with the pointer, pixel by pixel, drawn over the tabs it passes; it never leaves the strip's run
of repository tabs.

**Why this priority**: the reported defect - "nothing happens while dragging".

**Independent Test**: press a tab, move 40 px: the tab's picture is 40 px further.

**Acceptance Scenarios**:

1. **Given** four repository tabs, **When** the first is pressed and the pointer moves 40 px
   right (less than any reorder), **Then** the tab is drawn 40 px right of its place, over the
   left part of its neighbour (the neighbour's icon is covered).
2. **Given** a drag, **When** the pointer goes past the strip's left end, **Then** the tab stops
   at the left end.
3. **Given** a drag, **When** the pointer goes past the *New Tab* page and "+", **Then** the
   tab's right edge stops at the page's left edge; the page does not move.

---

### User Story 2 — The neighbours slide out of the way (Priority: P1)

While the user drags a tab over its neighbour, the neighbour slides smoothly to the place the
dragged tab left - not a jump.

**Why this priority**: the other half of "it is static and then jumps".

**Independent Test**: drag a tab over its neighbour's place; sample the neighbour's drawn
position: values between the old and the new place, monotonic, ending at the new place.

**Acceptance Scenarios**:

1. **Given** a drag of the first tab, **When** it has moved over its neighbour by the
   neighbour's width, **Then** the neighbour slides (about 150 ms, ease-out) to the first place.
2. **Given** the Windows animation effects off, **When** the same happens, **Then** the
   neighbour is at its new place at once.

---

### User Story 3 — The tabs glide into place on release or cancel (Priority: P2)

On release the dragged tab glides from where it was drawn into its place and becomes active (the
order changes once, as before); on Esc or when the mouse is taken away every tab glides back and
the order stays.

**Why this priority**: completes the motion; the order logic of 462 is unchanged.

**Independent Test**: release after a reorder / press Esc during a drag; sample the dragged
tab's drawn position; read the order.

**Acceptance Scenarios**:

1. **Given** a drag past a neighbour, **When** released, **Then** the tab glides into its slot,
   the order is the new one, the tab is active.
2. **Given** a drag past a neighbour, **When** Esc is pressed, **Then** the dragged tab and the
   neighbour glide back; the release afterwards does nothing; the order is unchanged.
3. **Given** a glide in progress, **When** the user presses a tab, **Then** the glide ends at
   once.
4. **Given** the animation effects off, **When** released, **Then** the tab is in its slot at
   once.

### Edge Cases

- The tabs change during a drag (a restore arrives, a tab closes): the drag ends without a move
  and nothing glides (462 FR-014).
- The tabs change during a glide: the glide ends at once, the tabs are at their places.
- The window is resized during a glide: the tabs are laid out for the new size (the glide may
  end at once).
- Only one repository tab: no drag (462), nothing moves.
- The active tab is dragged: it keeps the active look while dragged and stays active.
- A drag back to the tab's own place and a release: a click (462), the tab glides the last
  pixels back.
- High Contrast: the dragged tab has no hover fill (as before), but it is still drawn opaque on
  top.
- The window closes during a glide: the timer ends with the window.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: While a repository tab is dragged, it MUST be drawn with its left at the pointer's
  x minus the offset at which it was grabbed, clamped between the strip's left end and the left
  at which its right edge meets the first item after the repository tabs (the *New Tab* page or,
  without a page, the end of the repository tabs).
- **FR-002**: The dragged tab MUST be drawn after (on top of) every other tab, filled opaque.
- **FR-003**: The landing slot MUST follow the rule of the clarification (the panel strip's rule
  generalised to tabs of different widths); with equal widths it MUST equal the panel strip's
  `SalTabDragSlot` for every left; both ends MUST be reachable; it MUST depend only on the
  dragged tab's left (no flipping at a still pointer).
- **FR-004**: When the landing slot changes, every tab whose place changes MUST slide from where
  it is drawn to its new place over 150 ms with the ease-out `1 - (1 - t)^3`.
- **FR-005**: On release the order MUST change once (462: the strip asks the window to move the
  tab, which activates it and saves the order); the dragged tab MUST glide from where it was
  drawn into its slot, the other tabs from where they are drawn.
- **FR-006**: On a cancel (the window's Esc command, the Esc key read during the drag, a lost
  mouse capture, `WM_CANCELMODE`) every tab MUST glide back to its place, the order unchanged;
  the button's release afterwards does nothing (462).
- **FR-007**: A press on the strip during a glide MUST end the glide at once.
- **FR-008**: With the Windows animation effects off, every tab MUST be placed at once (no
  glide); the dragged tab still follows the pointer.
- **FR-009**: A change of the strip's items during a drag MUST cancel it without a move and
  without a glide (462 FR-014); a change during a glide MUST end the glide at once.
- **FR-012**: The tooltips of the strip MUST NOT show during a drag; the strip's window text
  MUST name the tabs in the order shown (462).
- **FR-010**: Nothing else changes: the keyboard moves, the click, the close button, the middle
  click, the context menu, the tooltips when nothing moves, the look of a still strip, the
  saving of the order, no new UI strings.
- **FR-011**: The strip MUST answer a probe seam with the drawn rectangle of an item (as 462's
  layout seam does), and a Debug-only seam MUST make the strip behave as with animation effects
  off (the probe must not change the user's Windows setting).

### Key Entities

- **Drawn position of a tab**: its layout place plus an offset that eases to zero (a glide), or,
  for the dragged tab, the pointer's place.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: After a 40 px move of a pressed tab, the painted tab is 40 px (±2) further
  (probe FOLLOW-PIXELS; before: 0 px).
- **SC-002**: A neighbour's drawn position sampled every ~15 ms after it starts to slide shows at
  least one value strictly between its old and new place, never moves backwards, and ends at the
  new place (probe SLIDE, DROP-GLIDE, CANCEL-GLIDE; before: the new place at the first sample).
- **SC-003**: The order after a drop and after a cancel is exactly as in 462 (probe DROP-ORDER,
  CANCEL-ORDER; probe462 drag rows stay PASS).
- **SC-004**: With the animation effects off, every tab is at its place at the first sample
  (ANIM-OFF rows).
- **SC-005**: The slot rule equals the panel strip's for equal widths over every left of a sweep
  and reaches both ends for random widths (saltests).

## Assumptions

- Assumption (autonomous run): the person's look at a real mouse drag (smoothness to the eye,
  Light / Dark / High Contrast, 150 % DPI) cannot be driven on the hidden desktop - a line of the
  release checklist.
- Assumption (autonomous run): the drag keeps 462's selection behaviour (the tab becomes active
  on the drop, not on the press) - the panel strip switches on the press because a panel tab is
  a location; in the Git Client a press that turns into a drag should not change the view under
  it until the drop (462 decided it).
