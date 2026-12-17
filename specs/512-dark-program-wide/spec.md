# Feature Specification: Dark theme - Code View and MD View chrome, submenu arrows, one dark look across the program

**Feature Branch**: `512-dark-program-wide`
**Created**: 2026-12-17
**Status**: Draft
**Input**: User description: "Backlog item dark-theme-code-view-md-view-chrome-and-program-wide-review - implement exactly what it describes." From backlog item dark-theme-code-view-md-view-chrome-and-program-wide-review.

## Background

In the Dark theme the program still does not look like one product. The maintainer reported on
2026-12-17, on tree `b97edcc8` (after feature 511), Windows 11, with two screenshots
(`evidence/attachments/codeview_2.png`, `evidence/attachments/mdview_1.png`):

1. a light line under the menu bar of Code View and Markdown Viewer (MD View) - the defect feature
   511 removed from PictView;
2. black, nearly invisible submenu arrows in those viewers' menus (*Colour scheme*, *Encoding*);
3. controls that do not fit the dark concept: checked checkboxes filled with the bright blue system
   accent colour in the core's *Configuration* and other dialogs; text boxes and combo boxes with an
   almost white border while they have the focus; and more to be found by reviewing screenshots of
   every window, dialog, menu and control state of the core and of the shipped plug-ins.

Measured at `a3e853aa` (the run's start; it differs from `b97edcc8` only in backlog files, so the
maintainer's screenshots reproduce the defects at HEAD) by reading the code:

- Code View and MD View (one shared design, feature 037) draw their menu items themselves but no
  submenu arrow, so the system adds its own black arrow; Git Client uses the same design (449). Git
  Client already paints over the light line under its menu bar; Code View and MD View do not.
- Checkboxes get the system's dark visual style, which fills a checked box with the accent colour;
  radio buttons in the same dialogs are drawn monochrome by the program (grey ring, dark inside,
  light dot), so the two kinds disagree.
- Text boxes and combo boxes get a system dark style whose focused border is light.
- Group box frames are drawn in very dark lines (`#101010` on `#2D2D2D`, about 1.3:1 - measured by
  511's verification).

The full before material (screenshots of the whole program, Dark and Default) is produced in the
run's material phase (maintainer decision 1a) and recorded in `fix-log.md`.

## Clarifications

### Maintainer decisions

- The run first analyses the problem and designs the SYSTEM it will follow, before any fix, and writes it down (fix-log). It is built on independent agents with separate roles: (a) agents that prepare the material - screenshots of every window, dialog, menu and control state of the core and the shipped plug-ins in Dark (Default as control); (b) independent UI reviewer agents that judge the screenshots for how the colours fit the dark concept and must describe and NAME each defect clearly (where, what, measured colour, why it is wrong); (c) one coordinating agent that consolidates the reviewers' findings and guards stability and consistency across the whole program (one palette, one rule per control kind); (d) further agents implement the fixes; (e) UI checker agents then review the result in several iterations - each gets the original screenshots, the original assessment report, the new screenshots and a new report on how each finding was addressed, and must verify it is done right or return it for another iteration - the maintainer wants a systematic, independently checked result (2026-12-17) - binding (it adds to the run's own steps - measuring first, the refute-first review, the probes, `fix-log.md` - and replaces none of them)
- Scope is program-wide, not only Code View and MD View: the Dark theme has problems across the program. The maintainer's examples: the white line under the main menu in Code View and MD View; black, invisible submenu arrows; bright blue checked checkboxes in the Configuration dialog; the nearly white focus border of text input boxes - the Dark look must be consistent everywhere (2026-12-17) - binding
- The related Dark Inbox items from feature 511 are covered by the program-wide analysis: group box frames nearly invisible (dark-theme-group-box-frames-are-nearly-invisible), PictView Zoom combo box white focus frame (dark-theme-pictview-zoom-dialog-combo-box-shows-a-white), the dark sheet tab strip's DPI insets (dark-sheet-tab-strip-icon-inset-and-selected-tab-growth-do). The reviewers include them, the fix handles them where they fall under the program-wide rules, and the closing report says per item whether it is fixed - the maintainer will revise those items afterwards (2026-12-17) - binding (the run changes none of those items; it reports on each)
- The File Comparator Colors-page repaint item (file-comparator-settings-the-colors-page-blocks-a-repaint-in) is related: the analysis takes it into account, and it runs right after this item (Next #2) - the maintainer (2026-12-17) - binding (the run does not fix the repaint block - that is the next item's work - and its material records what is seen of that page)
- Everything is tested in detail with before / after screenshots of the application, in several verification iterations until the UI checkers pass - the maintainer wants the result verified visually, not only by code (2026-12-17) - binding

### Session 2026-12-17

- Q: Which theme does the change touch? → A: only Dark; the Default theme, High Contrast and the
  Classic icon set draw exactly as before (autonomous run: item *Expected*).
- Q: Does the run fix the File Comparator *Colors* page repaint block? → A: no - the next item
  does; this run only records what its material shows of that page (the maintainer's decision,
  item Decisions).
- Q: Are the system's own (native, not program-drawn) menus and the system's common dialogs (Open /
  Save, Browse for folder, colour and font pickers) in scope? → A: no - they are drawn by Windows;
  the reviewers may name them, and such findings are recorded as limits, not fixed (autonomous run:
  conservative; 511 recorded native menus as a limit). Sharpened after the review (C1's R1): a
  menu bar the program creates itself (the core's internal viewer, File Comparator, Disk Map) is
  not a Windows-owned menu - it takes the program's owner-drawn dark menu technique and is in
  scope; menus Windows owns (system menus, shell-extension items) stay limits (autonomous run:
  item *Expected* "every other plug-in window with a menu bar").
- Q: Which controls count as "one rule per control kind"? → A: checkboxes, radio buttons, push
  buttons, text boxes, combo boxes, list boxes and list views, group boxes, tab strips, separators,
  focus rectangles, menus (bar, popup, submenu arrow, check mark, disabled item) and window chrome
  lines (menu bar, rebar, toolbar, status bar edges); each kind gets one look in Dark, written in
  the palette table of `fix-log.md` by the coordinator (autonomous run: item *Expected*).
- Q: What family of look does a checked checkbox take in Dark - a muted accent, or the
  monochrome look of the program's dark radio buttons (grey frame, dark inside, light mark)? → A:
  the monochrome family of the radio buttons, so the two kinds agree; the exact colours are the
  coordinator's palette table (autonomous run: recommended - the item says the accent "does not
  fit the dark concept", and one rule per control kind).
- Q: What does "every window, dialog, menu and control state" cover in the material? → A: a
  catalogue written in `fix-log.md` before the first capture: the main window with every menu-bar
  popup and the panels' context menu; every page of *Configuration*; the core's dialogs reachable
  by one command (Copy, Move, Delete, Find, Change Attributes, Change Directory, Pack / Unpack,
  Plugins Manager, Hot paths, User menu, Compare directories, About, ...); for every plug-in that
  `plugins.cfg` ships, its own windows (viewers with every menu and submenu), its configuration
  dialog or sheet with every page, and its main dialogs; and the control states checked,
  unchecked, disabled and focused where a dialog shows them. What a probe cannot drive is recorded
  NOT DRIVEN with the reason (autonomous run: item *Expected* and maintainer decision 1a; the
  conservative bound).
- Q: When do the UI checker iterations end? → A: after at least two iterations, once an iteration
  returns no finding as "not done right" of severity 4 or more; findings of severity 1-3 left in a
  final iteration become Inbox items (autonomous run: rule - maintainer decision 5 "until the UI
  checkers pass", and the maintainer's rule that a round with only severity 1-3 findings closes).

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Viewer windows have dark chrome and visible submenu arrows (Priority: P1)

A Dark-theme user opens a file in Code View or Markdown Viewer (and the Git Client) and sees no
light line under the menu bar; opening a menu that has submenus (*View > Colour scheme*,
*Encoding*), the user sees the submenu arrows clearly, also on the selected row.

**Why this priority**: the defects the maintainer reported first, with screenshots.

**Independent Test**: capture the viewer windows and their menus in Dark; count light pixels under
the menu bar and measure the arrow's contrast to the menu background.

**Acceptance Scenarios**:

1. **Given** the Dark theme, **When** Code View or MD View shows a file, **Then** the row of
   pixels between the menu bar and the window's content holds no light pixel.
2. **Given** the Dark theme and a viewer menu with a submenu item, **When** the menu opens,
   **Then** the submenu arrow is drawn in the item's text colour (at least 4.5:1 to the menu
   background; on the selected row in the selected text colour), and no black arrow remains.
3. **Given** a disabled submenu item, **When** the menu opens, **Then** its arrow is in the
   disabled grey, like its text.

---

### User Story 2 - Controls follow one dark palette (Priority: P1)

A Dark-theme user works in the core's *Configuration* and other dialogs of the core and of the
shipped plug-ins: a checked checkbox looks like a checked radio button's family (no accent blue),
a focused text box or combo box shows a calm border that still marks the focus, group box frames
are visible, and every control kind looks the same in every dialog.

**Why this priority**: the maintainer's program-wide examples; it decides how the whole program
feels in Dark.

**Independent Test**: capture the dialogs with their controls in each state (checked, unchecked,
disabled, focused, hot) in Dark and Default; measure the colours against the palette table.

**Acceptance Scenarios**:

1. **Given** the Dark theme, **When** a dialog shows a checked checkbox, **Then** no pixel of the
   box has the accent hue; the box, its mark and its frame use the palette's colours for checkboxes.
2. **Given** the Dark theme, **When** a text box or combo box gets the focus, **Then** its border is
   the palette's focus colour (not near white) and differs visibly from the unfocused border.
3. **Given** the Dark theme, **When** a dialog has a group box, **Then** its frame reaches the contrast the palette table sets for separators and frames, and the
   grouping is visible at a glance.
4. **Given** the Default theme, **When** the same dialogs open, **Then** they look as before the
   change.

---

### User Story 3 - The rest of the program reviewed and made consistent (Priority: P2)

Every other Dark defect that the independent UI reviewers name in the screenshots of the core and
the shipped plug-ins (light lines, light frames, unreadable text, controls off the palette) is fixed
when it falls under a program-wide rule of the palette, or recorded with its reason (a limit drawn
by Windows, a severity 6+ item, the next item's File Comparator page).

**Why this priority**: the maintainer's "consistent everywhere"; the extent is known only after the
material and the review.

**Independent Test**: the UI checkers compare the before and after material against the
consolidated findings, iteration by iteration, until each finding is accepted as done or recorded.

**Acceptance Scenarios**:

1. **Given** the consolidated findings list, **When** the fixes are in, **Then** each finding has a
   status (fixed / limit / Inbox item) and the checkers accepted each fixed one on the after
   screenshots.
2. **Given** the three related 511 items (group box frames, PictView Zoom combo focus frame, sheet
   tab strip DPI insets), **When** the run closes, **Then** the closing report states for each one
   whether it is fixed.

### Edge Cases

- A live theme switch (Dark to Default and back) while a viewer or dialog is open: the window
  follows the new theme; nothing stays half dark.
- A different DPI (per-monitor aware viewers): arrows, borders and glyphs scale with the window's DPI.
- Disabled controls (checkbox, edit, combo) keep the flat disabled look of 049 / 511.
- Keyboard focus cues hidden (`UISF_HIDEFOCUS`) or shown: the focus look follows the system rule.
- Push-like checkboxes and owner-drawn buttons are left as they are drawn now.
- A window the program does not draw (system dialogs, native menus): not changed; recorded as a limit.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: In Dark, Code View and MD View MUST show no light line between the menu bar and the
  content; Git Client keeps its dark line.
- **FR-002**: In Dark, the program-drawn menus of Code View, MD View and Git Client MUST draw the
  submenu arrow themselves in the item's text colour (normal, selected, disabled), and the system's
  black arrow MUST NOT be visible.
- **FR-003**: In Dark, checkboxes drawn by the program's dialogs (core and plug-ins) MUST use the
  palette's checkbox look - no accent colour - in their checked, unchecked, indeterminate, disabled
  and focused states, and hot where the control kind shows a hot look.
- **FR-004**: In Dark, text boxes and combo boxes MUST show the palette's border colours: one for
  rest, one for focus; the focus border MUST NOT be near white and MUST remain distinguishable from
  rest.
- **FR-005**: In Dark, group box frames MUST be visible at the palette's separator contrast.
- **FR-006**: The run MUST produce a palette table in `fix-log.md` - one rule per control kind -
  settled by the coordinating agent from the independent reviewers' findings, and every fix MUST
  follow it.
- **FR-007**: Every finding the reviewers name MUST end with a status: fixed (accepted by a UI
  checker on the after screenshots), a limit (with the reason), or an Inbox item (severity 6+ or a
  maintainer-owned question).
- **FR-008**: The Default theme, High Contrast and the Classic icon set MUST draw exactly as before;
  the probes compare Default captures before and after.
- **FR-009**: A live switch between Dark and Default MUST leave every changed window in the new
  theme's look.
- **FR-010**: Before / after screenshots of the core and the shipped plug-ins MUST be taken by probes
  on the hidden desktop, with the registry key backed up and restored, never on the maintainer's
  desktop.
- **FR-011**: The closing report MUST state for each related 511 item (group box frames, PictView Zoom
  combo focus frame, sheet tab strip DPI insets) whether it is fixed; the run does not change those
  items in the backlog.
- **FR-012**: The plug-in interface MUST NOT change (no new or changed exported function of the
  plug-in API); plug-ins use what they can reach today.
- **FR-013**: The material catalogue (windows, dialogs, menus, control states) MUST be written in
  `fix-log.md` before the first capture; each entry is captured in Dark and Default or recorded NOT
  DRIVEN with its reason.
- **FR-014**: The UI checker iterations MUST run at least twice and end only when an iteration
  returns no finding of severity 4 or more as "not done right".

### Key Entities

- **Material set**: the screenshots of one probe run (label `before`, `after1`, ...), per window /
  dialog / menu / control state, Dark and Default, with an index file naming each capture.
- **Finding**: one named defect - where (window, control), what, the measured colour, why it is
  wrong, severity, the reviewer(s) who named it; its status after the fixes.
- **Palette table**: per control kind and state the Dark colours (fill, border, mark, text), the
  source colour of the Dark palette they come from, and the contrast.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Light pixels in the row under the menu bar of Code View and MD View in Dark: 0 (before:
  the full width of the window).
- **SC-002**: The submenu arrows of the viewers' menus in Dark reach at least 4.5:1 against the menu
  background (before: black arrows, about 1.3:1).
- **SC-003**: No pixel of the accent hue in a checked checkbox of the core's *Configuration* and the
  captured plug-in dialogs in Dark (before: a filled blue box).
- **SC-004**: A focused text box or combo box border in Dark is darker than `#A0A0A0` in every channel
  and at least 1.5:1 away from the unfocused border (before: near white).
- **SC-005**: Group box frames in Dark reach at least the separator contrast of the palette table
  (before: about 1.3:1).
- **SC-006**: Default captures of every captured window equal the before run's (except for capture
  timing, recorded).
- **SC-007**: Every consolidated finding has a final status, and the last UI checker iteration
  returns no finding as "not done right".

## Assumptions

- Assumption (autonomous run): the program's own Dark palette (the theme's system colour table) is
  the source of every colour; the coordinator may choose among its colours and add none outside it
  unless no palette colour fits, which the palette table then records.
- Assumption (autonomous run): plug-ins reach the core's control theming through the theming the
  core already applies to their dialogs; a plug-in that draws a control itself is fixed in its own
  code.
- Assumption (autonomous run): Windows 11 build 26300 on the hidden desktop is the measuring
  platform; the maintainer's real-screen confirmation is owed as release-checklist lines.
- Assumption (autonomous run): the File Comparator *Colors* page (repaint block in Dark) may be NOT
  DRIVEN in the material, as in 511; the next item handles it.
