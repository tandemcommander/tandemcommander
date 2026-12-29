# Feature Specification: One modern font, Segoe UI, everywhere, following the Windows text size

**Feature Branch**: `570-segoe-ui-text-size`
**Created**: 2026-12-29
**Status**: Draft
**Input**: From backlog item segoe-ui-everywhere-and-the-windows-text-size. "The program mixes three fonts. Menus, panels, tabs, the status bar and tooltips use the font of Windows (Segoe UI 9); every dialog uses Tahoma 8, and some texts the program draws itself use Microsoft Sans Serif 8. The dialogs also ignore the text size a user sets in Windows (Settings > Accessibility > Text size, 100-225 %)." Expected: "No window of the program or of a shipped plug-in shows a text in Tahoma, Microsoft Sans Serif or another old interface font. A checker in the build refuses a new place with an old font. The text size of Windows is followed by the whole interface in the same way, up to a sensible maximum; at the maximum every dialog still fits its screen and no text is cut, in all languages and at every display scaling. At 100 % text size all texts fit in English and the 11 translations, in both themes; the fit tool and its tests measure with the new font. Fonts with a purpose of their own stay."

## Clarifications

### Maintainer decisions

- Every place with an old font changes, not only the dialogs: also texts the program and its plug-ins draw themselves - the goal is one consistent look (2026-12-29) - binding
- The old font is not kept as a setting; everything goes to Segoe UI (2026-12-29) - binding
- Everything follows the text size set in Windows, up to a sensible maximum (2026-12-29) - binding
- The maximum is 150 % of the normal text; a larger text size of Windows counts as 150 % - large dialogs must still fit common screens (2026-12-29) - binding
- One maximum for everything: menus, panels, tabs and bars have it too, though they follow Windows without a limit today - the whole program keeps one size (2026-12-29) - binding
- The self-extracting archives of ZIP and 7-Zip change as well, both the font and the text size, like the program (2026-12-29) - binding
- A change of the text size in Windows while the program runs shows at once in the main window, in a dialog when it is opened next (2026-12-29) - binding

### Session 2026-12-29 (autonomous run)

- Q: A dialog at 150 % may be larger than a small screen (Configuration at 1366 x 768), and a few dialogs do not fit a laptop with a high scaling even at the normal size in the new font, which is higher than the old one. What gives way? → A: the text of that dialog: it opens with the largest text, up to the text size of Windows, at which the whole dialog fits the monitor it opens on - below the normal 9 points only when 9 do not fit, never below 7; nothing is cut or left outside the screen (autonomous run: item *Expected* "at the maximum every dialog still fits its screen"; measured: 8 dialogs)
- Q: Dialogs take whole points, 125 % and 150 % of 9 points are 11.25 and 13.5. Which size do they get? → A: the nearest whole size not above the maximum: 11 and 13 points; the difference to menus and panels is at most one pixel at 100 % scaling (autonomous run: conservative)
- Q: Is "150 % of the normal text" measured from the setting or from the size of the text? → A: from the size: no interface text is larger than 13.5 points at the scaling of its window, whatever set it (autonomous run: decision "one maximum for everything")
- Q: The font of menus and panels is the one Windows reports, on some Windows languages another face (Chinese, Japanese). Does the program replace it? → A: no; they stay with the font of Windows, dialogs use Segoe UI, whose missing letters Windows takes from its own fallback font (autonomous run: item Problem and Approach)
- Q: Plug-ins that are in the tree but not shipped? → A: their templates stay; what they take from shared code changes with it (autonomous run: item *Expected* names shipped plug-ins)
- Q: Title bars are drawn by Windows, which gives them the full text size without a limit. Does the program change them? → A: no; the maximum holds for what the program draws, the title bar of a window belongs to Windows (autonomous run: conservative)
- Q: Texts deliberately larger or smaller than the normal one (a heading, the name in the splash screen, the small texts of the Git client)? → A: they keep their ratio to the normal text and grow with it (autonomous run: decision "everything follows the text size")

## User Scenarios & Testing *(mandatory)*

### User Story 1 - One look (Priority: P1)

A user opens Configuration, Copy, Find or a dialog of a plug-in and sees the same font as in menus and panels, in their language, with every text whole.

**Why this priority**: it concerns every window of the program and is the main point of the item.

**Independent Test**: every dialog of the program and of the shipped plug-ins is created in every language; the font of every control is read and every text measured against the room it has.

**Acceptance Scenarios**:

1. **Given** the normal text size, **When** any dialog, message, heading or the splash screen is shown, **Then** its text is in Segoe UI 9 points or a size derived from it, or in a fixed-width font or a font the user chose.
2. **Given** any of the 12 languages, both themes and any display scaling, **When** a dialog is shown, **Then** no text is cut and nothing overlaps.
3. **Given** a stored size of a window from an earlier version, **When** the window opens, **Then** nothing in it is cut.

### User Story 2 - Larger text (Priority: P1)

A user who needs larger text sets it in Windows; dialogs, messages, menus, panels and bars of the program follow.

**Why this priority**: these users cannot get larger text in the dialogs today.

**Independent Test**: with the text size set to 125, 150 and 225 % in Windows the fonts of the main window, a menu and several dialogs are read; the last two sizes give the same result.

**Acceptance Scenarios**:

1. **Given** a text size of 125 %, **When** the program runs, **Then** all its interface texts have 125 % of their normal size (dialogs the nearest whole point).
2. **Given** a text size of 225 %, **When** the program runs, **Then** all its interface texts have the size of 150 %.
3. **Given** the maximum and a monitor of 1366 x 768 at 100 %, **When** any dialog opens, **Then** it lies whole on the monitor and no text is cut.
4. **Given** the program runs, **When** the text size is changed in Windows, **Then** the main window has the new size without a restart and the next dialog opens with it; an open dialog keeps working.

### User Story 3 - Self-extracting archives (Priority: P2)

Somebody receives a self-extracting archive made by the program; its windows look like the program and follow their text size.

**Independent Test**: archives made by ZIP and 7-Zip are started; their windows are checked as in stories 1 and 2.

**Acceptance Scenarios**:

1. **Given** an archive made by the new version, **When** it is started at 100 % and 150 %, **Then** its windows are in Segoe UI of the right size with no text cut, in each of its languages.
2. **Given** an archive made by an earlier version, **When** the program lists, tests or updates it, **Then** it works as before.

### User Story 4 - The old fonts do not come back (Priority: P3)

A developer who adds a dialog or a drawn text with an old font is told by the build.

**Independent Test**: a place with an old font is added to a copy of the tree; the check fails and names it; a place marked with its reason passes.

**Acceptance Scenarios**:

1. **Given** a new dialog template with an old font or a drawn text with a stock interface font, **When** the build runs, **Then** it fails and names the file and line.
2. **Given** a place that must stay, marked with its reason, **When** the build runs, **Then** it passes.

### Edge Cases

- Segoe UI has no Chinese letters: line heights and widths of the Chinese interface.
- A dialog that opens on a monitor of another scaling than the main window, or is moved to one.
- A dialog that builds or resizes its own controls (Find, Configuration, Copy with its options, lists with columns).
- A property sheet of Windows, whose frame Windows builds with its own font, holding pages of the program.
- Dialogs of Windows itself (open a file, browse for a folder, colours, print) keep the font Windows gives them.
- A user who set the interface font of Windows smaller than normal.
- Plug-ins of others that bring their own templates keep their font.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Every dialog, message, heading, splash screen and self-drawn text of the program and of the shipped plug-ins MUST use Segoe UI, except fixed-width fonts and fonts the user chose.
- **FR-002**: There MUST be no setting for the old font.
- **FR-003**: The size of every interface text MUST follow the text size of Windows, 100 to 150 %; a larger one counts as 150 %, for menus, panels, tabs and bars too.
- **FR-004**: One rule MUST decide the size for the program, the plug-ins and the self-extractors, and be covered by unit checks.
- **FR-005**: A dialog that would not fit the working area of its monitor MUST be opened with the largest text at which it fits, 7 points at least.
- **FR-006**: At every text size from 100 to 150 % and every display scaling no text of a dialog may be cut, in English and the 11 translations; the fit tool and its tests MUST measure with the new font at those sizes.
- **FR-007**: A change of the text size while the program runs MUST show in the main window at once and in a dialog when it is opened next.
- **FR-008**: The self-extractors of ZIP and 7-Zip MUST follow FR-001 and FR-003, and archives of earlier versions MUST keep working.
- **FR-009**: The build MUST fail for a new place with an old interface font; a place that must stay is marked with its reason.
- **FR-010**: The plug-in interface MUST stay unchanged; plug-ins of others keep working and keep their fonts.
- **FR-011**: Stored window sizes of earlier versions MUST not lead to a cut dialog.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: 0 controls in an old font in all dialogs of the program and the shipped plug-ins (today all of them).
- **SC-002**: 0 texts cut in all dialogs, 12 languages, at 100, 125 and 150 % text size.
- **SC-003**: At a text size of 225 % the main window, menus and dialogs are pixel for pixel as large as at 150 %.
- **SC-004**: Every dialog lies whole on a screen of 1366 x 768 at the maximum text size.
- **SC-005**: After a change of the text size the main window has the new size within 2 seconds without a restart.
- **SC-006**: The check finds 100 % of planted old-font places and none in the finished tree.

## Assumptions

- Assumption (autonomous run): Segoe UI is part of every Windows the program supports.
- Assumption (autonomous run): the texts the browser component of the viewers shows (documents) are content, not interface.
- Assumption (autonomous run): an open dialog keeps its size after a change of the text size (decision "when it is opened next").
- Real screens, two monitors and the look are confirmed by a person (release checklist).
- Assumption (autonomous run): no released build contains the self-extractor stubs, so no archive can be made with one; story 3 is proved on the compiled stubs or, where their project does not build, on their templates.
