# Feature Specification: Markdown Viewer - reload the file (F5, automatic refresh), keep the scroll position

**Feature Branch**: `430-mdview-reload`
**Created**: 2026-11-29
**Status**: Draft
**Input**: User description: "Backlog item prohlizec-markdown-refresh (backlog/items/prohlizec-markdown-refresh/desc.md) - implement exactly what it describes." From backlog item prohlizec-markdown-refresh.


## Background

GitHub issue #35: a user reads a Markdown file in the Markdown Viewer while another program (an
AI agent) keeps adding to it. The viewer shows the file as it was when it was opened; there is no
command to read it again, so the user closes the viewer and opens the file once more - and loses
the reading place each time. The maintainer meets the same need and wants the viewer to reload by
itself when the file changes.

Measured at `fa700a08` (by reading the code, reachable from the user action "press F5 in a Markdown
Viewer window"):

- The viewer's keyboard table has no F5, and no command of the viewer reads the file again (the
  file is read only when the window opens a file). The engine's own F5 is switched off.
- Nothing in the plug-in watches the file on disk.
- Every rebuild of the page (color scheme, Follow System Theme, View Source, Load Remote Images, a
  new find term, Page Width) loads a new copy of the document, which opens at the top - the gap
  recorded in the related item `markdown-viewer-a-scheme-width-or-view-source-change-shows`.
- The shared WebView2 host offers the plug-in no way to read or set the page's scroll position;
  the page itself runs no scripts (the lockdown of feature 021).

## Clarifications

### Maintainer decisions

- The Markdown Viewer gets *View > Refresh* (F5), which reads the open file from disk again and shows the new content - the reporter's and the maintainer's request (2026-11-29) - binding
- The viewer gets an option *Automatic refresh*, global for the whole Markdown Viewer (all its windows, kept in the plug-in's configuration); when it is on, the viewer watches the open file and reloads it by itself when the file changes on disk - live preview while the source is edited in an external editor or written by an agent (2026-11-29) - binding
- Every reload, by F5 or automatic, keeps the current scroll position; a reload never shows the document from the top - otherwise live preview is unusable (2026-11-29) - binding
- This item also solves the scroll position for every other rebuild of the page (color scheme, Follow System Theme, View Source, Load Remote Images, a new find term, Page Width) with the same mechanism; it covers the item `markdown-viewer-a-scheme-width-or-view-source-change-shows` - one mechanism, not two (2026-11-29) - binding except: closing the item `markdown-viewer-a-scheme-width-or-view-source-change-shows` left to the maintainer (§0.4: a run never changes another item's status; the item's *Notes* say the maintainer closes it)
- The mechanism may extend the shared host `CTcWebHost` (`src/common/webhost/`), for example a host-side `ExecuteScript` that reads and sets the scroll position while document scripts stay off; it is added once, as a coordinated change under `architecture/11-webview2-integration.md`, and the Code Viewer keeps building and working - the binding contract forbids a copy in the plug-in (2026-11-29) - binding
- "Keep the scroll position" means the same vertical pixel offset (`scrollY`), clamped to the new document height - text added below the reading place must not move the view, as a fraction would (2026-11-29) - binding
- An automatic reload starts 300 ms after the last change notification for the file; every new notification within that time restarts the wait - one reload per burst of writes, still a live preview (2026-11-29) - binding
- If the file cannot be read at an automatic reload (locked, being written), the viewer retries 3 times, 300 ms apart, and only then reports the error and keeps the last content - a save in progress is not an error (2026-11-29) - binding
- *Automatic refresh* is switched by a checked item *View > Automatic Refresh* and by the same checkbox in the plug-in's *Configuration* dialog; both control the one global setting, and a change in one window applies at once to every open Markdown Viewer window - one setting, no per-window state (2026-11-29) - binding
- *Automatic refresh* is off by default - the viewer never starts watching files unless the user turns it on (2026-11-29) - binding

### Session 2026-11-29

- Q: Where do the two new commands go in the menu, and with which mnemonics? → A: at the end of
  the *View* menu after a separator: `Re&fresh` with `F5` and `&Automatic Refresh` (checked when on);
  F and A are free in the View menu (autonomous run: conservative - existing items keep their place
  and letters).
- Q: How is a read error of a reload reported? → A: with the viewer's usual message box (the one the
  viewer uses for "Text not found"), naming the file and the system's reason and saying the last
  content stays shown; while that box is open for a window, no second box is shown for it, and the
  automatic mode waits for the next change after it is closed (autonomous run: conservative - the
  viewer's existing way to report, no new UI).
- Q: Does F5 retry an unreadable file like the automatic mode? → A: no, F5 reports at once; the
  decision on retries names the automatic reload (autonomous run: item - the decision's wording).
- Q: What does the Configuration dialog's checkbox say? → A: `&Automatic refresh`, under the
  existing *Keep the rendering engine ready* option, with a wrapping explanation below it in the
  same layout as that option ("Every Markdown Viewer window reads its file again by itself shortly
  after the file changes on disk; the reading position is kept.") (autonomous run: item - the
  decision names the option *Automatic refresh*; a one-line label with the explanation was too
  long for the dialog in every translation - measured at the first `.slt` refresh, fix-log).
- Q: Does an F5 rebuild the page when the content did not change? → A: yes - F5 always reads and
  rebuilds (the user asked for it; the scroll offset is kept); only the automatic mode skips an
  unchanged content (FR-013) (autonomous run: conservative - an explicit command does what it says).

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Refresh with F5 and keep the reading place (Priority: P1)

A user has a long Markdown file open in the Markdown Viewer and has scrolled to the middle.
Another program appends text to the file. The user presses F5 (or chooses *View > Refresh*): the
viewer reads the file again and shows the new text, and the part of the document the user was
reading stays where it was on the screen.

**Why this priority**: it is the reporter's request and the base the automatic mode builds on.

**Independent Test**: open a long file, scroll down, append text from outside, press F5: the new
text is in the page and the scroll offset is the same as before.

**Acceptance Scenarios**:

1. **Given** a file open and scrolled down by N pixels, **When** text is appended and the user
   presses F5, **Then** the page shows the appended text and is still scrolled by N pixels.
2. **Given** a file open, **When** the file is shortened so that the page is shorter than the old
   offset and the user presses F5, **Then** the page shows the new text scrolled as far as the new
   page allows (never past its end, never back to the top unless the page is shorter than a screen).
3. **Given** a file open, **When** the file was deleted or cannot be read and the user presses F5,
   **Then** the viewer says the file could not be read and keeps showing the last content.
4. **Given** View Source is on, **When** the user presses F5, **Then** the source of the new file
   content is shown, still in View Source, at the same offset.

---

### User Story 2 - Every rebuild keeps the reading place (Priority: P1)

A user reading the middle of a long document changes the color scheme (menu or F9), toggles Follow
System Theme, View Source (Ctrl+U), Load Remote Images, or the Page Width, or searches for a term
without a match. The page is rebuilt, and the reading place stays where it was instead of jumping
to the top.

**Why this priority**: a maintainer decision of the item; the same mechanism as story 1.

**Independent Test**: scroll a long document down, change the scheme: the scroll offset is the same.

**Acceptance Scenarios**:

1. **Given** a document scrolled down by N pixels, **When** the color scheme changes, **Then** the
   page is still scrolled by N pixels (clamped to the new page height).
2. **Given** the same, **When** View Source is switched on or off, **Then** the new page is scrolled
   by N pixels, clamped to its height.
3. **Given** a find term with a match, **When** the search moves to a match, **Then** the page
   scrolls to the match as before (a jump to a match is not overridden by the kept offset).

---

### User Story 3 - Automatic refresh (live preview) (Priority: P2)

A user turns on *View > Automatic Refresh* (or the checkbox in the plug-in's *Configuration*). From
then on every open Markdown Viewer window watches its file and reloads it by itself shortly after
the file changed on disk, keeping the reading place. A burst of writes gives one reload; a file
that is being saved (locked) is tried again and not reported as an error.

**Why this priority**: the maintainer's wish beyond the reporter's request; builds on story 1.

**Independent Test**: turn the option on, append text from outside without touching the viewer:
within about a second the viewer shows the new text at the same offset.

**Acceptance Scenarios**:

1. **Given** the option is off (the default), **When** the file changes, **Then** nothing happens
   in the viewer.
2. **Given** the option is on, **When** the file changes, **Then** the viewer reloads it 300 ms
   after the last change notification, keeping the scroll offset.
3. **Given** the option is on, **When** the file is written many times within a short burst (each
   write less than 300 ms after the one before), **Then** the viewer reloads once, after the burst.
4. **Given** the option is on, **When** an editor saves by writing a temporary file and renaming it
   over the open file, **Then** the viewer reloads.
5. **Given** the option is on, **When** the file is locked by its writer at the reload, **Then** the
   viewer tries again 3 times, 300 ms apart; if a try succeeds the new content is shown and no
   error appears; if all fail, the viewer says the file could not be read and keeps the last content.
6. **Given** two viewer windows are open, **When** the option is switched in one of them (or in the
   Configuration dialog), **Then** both windows follow at once (the menu check mark and the watching).
7. **Given** the option is on, **When** the program is closed and started again, **Then** the
   option is still on; **When** it was never set, **Then** it is off.

### Edge Cases

- The file is in a folder that cannot be watched (some network or virtual file systems): automatic
  refresh does nothing for that window; F5 still works; no error is shown for the missing watch.
- Other files in the same folder change: no reload of the open file.
- The file content did not change (a write that left the same text, a time stamp only): an
  automatic reload does not rebuild the page.
- A reload makes the file larger than the viewer's rendering limit: it is shown as source, as it is
  when such a file is first opened.
- A rebuild is requested while the previous one is still loading: the page ends at the offset the
  user had before the first of them (the offset is not read from a page that has not been restored yet).
- The viewer window is closed while a reload or a retry is waiting: nothing happens after the close.
- The error message of an automatic reload is open and the file changes again: no second message
  over the first; the next change after the message is closed reloads again.
- A file viewed from an archive (a temporary copy) never changes: automatic refresh does nothing.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The viewer MUST offer *View > Refresh* with the shortcut F5, which reads the open
  file from disk again (by the same reading rules as the first open: encoding detection, the size
  limit, the binary placeholder) and shows the new content.
- **FR-002**: A refresh MUST keep the window's other state: color scheme, page width, zoom, View
  Source, Load Remote Images and the find term (its matches are marked again in the new content; the
  current match index starts over).
- **FR-003**: When the file cannot be read at a refresh (gone, locked, no access), the viewer MUST
  tell the user in a message box (the file and the system's reason) that the file could not be read
  and MUST keep showing the content it read last; F5 reports at once, without retries; at most one
  such box is open per window.
- **FR-004**: Every rebuild of the page - refresh by F5, automatic refresh, color scheme (menu, F9,
  Shift+F9), Follow System Theme, View Source, Load Remote Images, Page Width, a new find term
  without a match, a configuration change broadcast - MUST keep the vertical scroll offset in CSS
  pixels, clamped by the new page's height.
- **FR-005**: A rebuild that jumps to a find match MUST keep jumping to the match (the kept offset
  is not applied over it).
- **FR-006**: When rebuilds follow each other before the previous page finished loading, the page
  MUST end at the offset the user had before the first of them.
- **FR-007**: The page MUST still run without document scripts; reading and setting the offset is
  done by the shared host (`CTcWebHost`), added once as a coordinated change of
  `architecture/11-webview2-integration.md`; the Code Viewer MUST build and behave unchanged.
- **FR-008**: The viewer MUST offer an option *Automatic refresh*, one setting for all Markdown
  Viewer windows, stored in the plug-in's configuration, off by default (also when the stored value
  is missing or not a number of the expected type).
- **FR-009**: The option MUST be switchable by a checked menu item *View > Automatic Refresh* (at
  the end of the View menu, after *View > Refresh* F5 and a separator) in every viewer window and by
  a checkbox *Automatic refresh* (with an explanation below it) in the plug-in's
  *Configuration* dialog; a change from either
  place MUST apply at once to every open viewer window (check mark and watching).
- **FR-010**: While the option is on, each viewer window MUST watch its file for changes on disk:
  writes, size changes, the file being created, deleted or renamed onto (an editor's save by
  rename). Changes of other files in the folder MUST NOT trigger a reload. While the option is off,
  no window watches any file.
- **FR-011**: An automatic reload MUST start 300 ms after the last change notification for the
  file; every notification within that time restarts the wait.
- **FR-012**: When the file cannot be read at an automatic reload, the viewer MUST try again 3
  times, 300 ms apart; only when the last try fails does it report the error (FR-003) and keep the
  last content. A change notification during the retries starts the wait of FR-011 again.
- **FR-013**: An automatic reload whose new content equals the content shown MUST NOT rebuild the page.
- **FR-014**: The watch MUST stop when the window closes, when the option goes off, and before
  the plug-in unloads; nothing of a closed window may run afterwards.
- **FR-015**: A failure to start a watch (a file system that does not support it) MUST NOT show an
  error; F5 keeps working.
- **FR-016**: New menu and dialog texts MUST be translated in every enabled language (the two-stage
  `.slt` refresh).

### Key Entities

- **Automatic refresh setting**: one on/off value of the Markdown Viewer, stored with the plug-in's
  other settings, default off.
- **Kept scroll offset**: the vertical offset in CSS pixels read from the page before a rebuild and
  set on the new page once it has loaded; kept per window.
- **Reload wait**: per window - the pending reload (300 ms after the last notification) and the
  number of failed tries (0 to 3).

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: After F5 on a scrolled long file with appended text, the page shows the new text and
  its scroll offset differs from the offset before by 0 pixels (or by the clamp only).
- **SC-002**: With automatic refresh on, an outside append is shown within 1.5 seconds without any
  action in the viewer, at the same offset.
- **SC-003**: A burst of 10 writes 100 ms apart gives exactly one automatic reload.
- **SC-004**: After a color scheme change and after View Source, the scroll offset is the same as
  before (0 pixels of difference, or the clamp).
- **SC-005**: With the option off (the default), changes of the file cause no reload and no watch
  exists.
- **SC-006**: The Code Viewer's existing probe or smoke check behaves as before the change.

## Assumptions

- Assumption (autonomous run): the scroll offset is kept per window in the viewer; the engine's
  zoom is the same before and after a rebuild, so CSS pixels are the right unit.
- Assumption (autonomous run): a horizontal offset is not kept (the page wraps text; the decision
  names the vertical offset).
- The Code Viewer gets no refresh in this feature (item *Notes*: not part of this item).
- The scroll position on a real screen driven by a real wheel is a person's check, a line of the
  release checklist (item *Notes*).
