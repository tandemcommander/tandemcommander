# Feature Specification: Smooth Git Client operation feedback

**Feature Branch**: `503-git-ui-smooth`
**Created**: 2026-12-15
**Status**: Draft
**Input**: Backlog item `git-client-ui-is-not-smooth-the-progress-window-flickers-and` - "Git Client UI is not smooth: the progress window flickers and the window flashes". From backlog item git-client-ui-is-not-smooth-the-progress-window-flickers-and.

## Clarifications

### Maintainer decisions

- The fix is tested several times, independently, for smooth repainting of the Git Client's windows (the progress window, the veil, the strip, the banner): repeated measurements of the repaints and of the visibility timeline before and after the fix, each confirmed by an independent check (a separate agent or a separate probe run) - the maintainer wants proof that the windows repaint smoothly, not one passing run (2026-12-15) - binding

### Session 2026-12-15 (autonomous run)

- Q: Does the window's 0.3 s appearance delay change, or does a shown element stay a minimum time? → A: The 0.3 s delay stays (451 / 461: quick operations stay silent); every element, once shown, stays at least 1 s (autonomous run: item - "the delays' purpose" keeps working; the item names a minimum visible time).
- Q: Does the repository lock last longer because the window stays its minimum time? → A: No - the lock (commands refused, the veil blocking input) still ends at a clean success's end (461 FR-021); only the look lingers: the window shows "finished" and takes no input, the veil fades out and lets clicks through (autonomous run: conservative - keeps 461's lock decision).
- Q: When does the strip appear? → A: Together with the window and the veil (0.3 s instead of 0.4 s), so one moment changes the screen instead of two (autonomous run: item - "appear / go without a hard jump"; the delay's purpose, silence for quick operations, is kept).
- Q: How does the strip avoid the jump of the views? → A: While it shows the active tab's operation (the views are veiled and locked then), it lies over the bottom of the views instead of shrinking them; a strip of the window's own error or of a clone keeps today's place (autonomous run: conservative - the views never move for an operation; unlocked views are never covered once the veil is gone: the strip's 1 s hold after the unlock ends no later than the veil's, so it lies only over veiled views - review 1).
- Q: What does the percent next to the phase show once the bar is one overall bar? → A: The bar's own value (the step's overall progress across Git's phases), so the label never disagrees with the bar; the strip and the taskbar show the same value (autonomous run: conservative - one number in three places).
- Q: Which pace? → A: Percent and detail at most four changes a second (250 ms); a phase name stays at least 0.8 s unless the run stops, waits for a window or for the background fetch (autonomous run: item - "about four times a second", "a phase stays visible long enough to read").
- Q: Veil fade timing? → A: In 150 ms, out 200 ms; none when Windows animation effects are off (autonomous run: recommended - 463's rule for the tab glide).
- Q: Do the veils of a locked repository's diff windows change too? → A: They fade in and out the same way (one veil); their show / hide decision stays 461's (no minimum time) (autonomous run: conservative - the item names the Git window's veil).
- Q: What does a window that stays its minimum time after a clean success show? → A: The success heading with its icon and the bar full; its layout does not change and it takes no input; the status bar's "finished" note comes at the end as today (autonomous run: conservative - no resize at the end, FR-007).
- Q: Stale banner with AutoRefresh on? → A: Never shown; the refresh runs on the window's activation, on a tab switch, after a running operation (its end refreshes) and also when the progress window is activated (autonomous run: item; the last case so no stale state is left without a hint or a refresh).

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A running operation's window paints calmly (Priority: P1)

A person pulls, pushes or fetches. The progress window shows the phase, the bar, counts and time. Nothing in it flickers: the texts change at a readable pace, the bar moves forward steadily and never jumps back between Git's phases, and the window keeps its size while the operation runs.

**Why this priority**: every operation of the Git Client shows this window; flicker here is the most visible nervousness.

**Independent Test**: probe503 row LONG - a pull receiving ~2 MB at a limited rate; the window's paints straight to the screen, its height, the bar's mode switches and backward jumps, the time each phase text stayed, and the text change rates are measured.

**Acceptance Scenarios**:

1. **Given** a running pull with progress, **When** Git moves from receiving to resolving, **Then** the bar does not go back and the percent never decreases within the step.
2. **Given** a running operation, **When** its counts and rate change many times a second, **Then** the percent and detail lines change at most about four times a second.
3. **Given** a short phase of Git (e.g. the server compressing for 0.1 s), **When** it is shown, **Then** it stays at least 0.8 s before the next phase's name replaces it.
4. **Given** a running operation, **When** any line changes, **Then** the window paints it through an off-screen buffer (no erase visible on the screen).
5. **Given** an operation with a step that cannot be cancelled, **When** its note "cannot be cancelled" appears after 1 s, **Then** the window's height does not change (its line was reserved).

---

### User Story 2 - Nothing flashes for a quick operation (Priority: P1)

A pull that takes about a second shows the progress window, the veil and the strip. They either stay away (operations under 0.3 s) or, once shown, stay at least a second, fade (the veil) and go without moving the views; the toolbar greys only together with the veil.

**Why this priority**: quick operations are the most frequent; the flash of a large area is the reported problem.

**Independent Test**: probe503 row SHORT (fast and slow remote), the timeline of the window, veil (and its alpha), strip, toolbar look and a list's height.

**Acceptance Scenarios**:

1. **Given** a pull of 0.4 - 1.3 s, **When** it ends successfully, **Then** the window, the veil, the strip and the toolbar's disabled look each were shown 1 s or more, or not at all.
2. **Given** the veil appears or goes, **When** Windows animation effects are on, **Then** its opacity changes in steps (fade), not at once.
3. **Given** an operation of the active tab, **When** the strip appears and disappears, **Then** the views keep their size and place.
4. **Given** a quick success, **When** it ends, **Then** the repository is unlocked at once (commands work), even while the "finished" window still shows.

---

### User Story 3 - No "repository changed" banner flash with AutoRefresh (Priority: P2)

With *AutoRefresh* on (the default), returning to the Git window after files changed, or switching to a tab that changed in the background, refreshes without showing the "The repository changed. Press F5 to refresh." banner and without moving the views. With *AutoRefresh* off the banner stays as today.

**Why this priority**: happens at every return to the window, but only when something changed.

**Independent Test**: probe503 rows BANNER, BANNER-TAB, BANNER-OFF.

**Acceptance Scenarios**:

1. **Given** AutoRefresh on and the window not in front, **When** a file of the repository changes and the window is activated, **Then** the banner is never shown and the state is refreshed.
2. **Given** AutoRefresh on, **When** a background tab changed and is switched to, **Then** no banner is shown and the tab refreshes.
3. **Given** AutoRefresh off, **When** the repository changes, **Then** the banner shows and stays until a refresh, as before.

### Edge Cases

- A run that fails or is cancelled keeps its window until closed (461): unchanged; its end view may change the height once at the end.
- The user switches the tab while a "finished" window lingers: the window goes at once (it belongs to the other tab).
- A modal box opens while a window lingers: it is hidden and destroyed after the box (rule 143).
- A new operation starts while a window lingers: the old one goes at once.
- The window is minimised: the system hides owned windows; the linger ends with it.
- High Contrast: the veil uses its alpha 170 and fades the same way; texts use system colours.
- The stale banner when AutoRefresh is on and an operation runs: the operation's end refreshes (it calls the refresh), so the state is never left stale.
- A step without progress after one with progress (pull: fetch, then merge): the bar becomes an activity bar once at the step change.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The progress window MUST paint its texts, the bar and its own background through an off-screen buffer in every state and theme; a text or value change repaints only the control that changed.
- **FR-002**: The bar MUST be repainted only when its value or its activity animation changes; its range is set once.
- **FR-003**: A layout change of the progress window MUST repaint only what moved, appeared or went (no whole-window erase).
- **FR-004**: Within one step, the bar MUST show one overall value across Git's phases that never decreases (one activity of the step: Git's pack phases from the first one seen; a new pack sequence - `fetch --all`, the next remote - and another activity - LFS transfer, filtering, rebasing - start again from 0 %, review 2); once a value was shown in a step, the bar MUST NOT switch back to the activity (marquee) mode in that step, except when the run is stopping.
- **FR-005**: The percent and the detail lines MUST change at most four times a second; a phase name MUST stay at least 0.8 s, except for the states stopping, waiting for a window, waiting for the background fetch and the end.
- **FR-006**: The percent shown in the window, the strip and the taskbar MUST be the bar's value.
- **FR-007**: While a run runs, the progress window MUST keep its height: the note's line is reserved from the start when the run has a step that cannot be cancelled.
- **FR-008**: The progress window, once shown, MUST stay at least 1 s; a clean success ending earlier leaves it shown as "finished" (no input) for the rest of that second, then it goes. The lock MUST end at the success's end as before (461).
- **FR-009**: The veil MUST fade in and out (opacity steps) when Windows animation effects are on, and stay at least 1 s once shown; while it lingers after the lock ended it MUST let mouse input through.
- **FR-010**: The toolbar's disabled look (and the commit bar's) MUST follow the veil, not the lock's start; commands of a locked repository are still refused (with the beep) from the start.
- **FR-011**: The strip MUST appear together with the window (0.3 s), stay at least 1 s once shown, and while it shows the active tab's operation it MUST lie over the views instead of moving them.
- **FR-012**: With AutoRefresh on, the "repository changed" banner MUST NOT be shown; a stale tab MUST be refreshed on the Git window's activation, on the progress window's activation, on a tab switch and at an operation's end. With AutoRefresh off, behaviour is unchanged.
- **FR-013**: The decisions of 451, 457, 461 MUST keep working: quick operations under 0.3 s show nothing, the lock and the refusal of commands, the veil's input blocking while locked, the failure and cancel views kept until closed, screen-reader announcements, the status bar's "finished" note.
- **FR-014**: The probe seams MUST report the toolbar's locked look (`TcGit.TbLocked`), the active tab's stale state (`TcGit.Stale`) and the progress window's paints (`TcGit.PwPaint`, `TcGit.PwScreen`), marked by `TcGit.Seam503`.
- **FR-015**: (maintainer decision) The smoothness is proven by repeated measurements before and after the fix (probe503, at least three runs each) and confirmed independently (a separate probe run by an independent reviewer).

### Key Entities

- **Paced value**: a text or number shown with a minimum time between changes.
- **Shown hold**: when an element was shown; it stays until a minimum time has passed.
- **Overall bar**: the step's progress mapped from Git's phase and percent into one monotonic value.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: While an operation runs, the progress window paints straight to the screen at most 0.5 times a second (before: every paint of the bar and the lines, ~35 a second).
- **SC-002**: In a 6 s download: 0 backward jumps of the bar, at most 2 mode switches, percent and detail changes at most 4.5 a second (before: 1 jump of 99, 7.5 changes a second), no phase shown under 0.6 s (before: 94 ms).
- **SC-003**: For a pull of about 1 s, every shown interval of the window, the veil, the strip and the toolbar's disabled look is 0.9 s or longer (before: 0.53 - 0.77 s); the views' height does not change (before: 18 px jump).
- **SC-004**: With AutoRefresh on, the banner is shown 0 ms on activation and on tab switch (before: 411 - 458 ms); with AutoRefresh off it is shown and kept.
- **SC-005**: The above hold in three consecutive probe runs after the fix, and in an independent reviewer's run.

## Assumptions

- Assumption (autonomous run): the visual result itself (no visible flicker to a human eye at 60 Hz, the fade's look) needs a person with a screen recording - a line of the release checklist; the probe measures paints to the screen, timelines and values.
- Assumption (autonomous run): the 1 s minimum and the 0.8 s phase dwell are constants in the pure rules (`salgitprogress.h`), tested by saltests.
- Assumption (autonomous run): probes 451 / 461 rows that measure "the window closes within 0.15 s of the end" change by design for operations shorter than 1.3 s (FR-008).
- No new UI string is needed.
