# Feature Specification: Code Viewer search - reuse the Find window text and the last term, select it

**Feature Branch**: `432-viewer-find-state`
**Created**: 2026-11-29
**Status**: Draft
**Input**: User description: "Backlog item prohlizec-souboru-vylepseni-hledani (backlog/items/prohlizec-souboru-vylepseni-hledani/desc.md) - implement exactly what it describes." From backlog item prohlizec-souboru-vylepseni-hledani.

## Background

GitHub issue #27 (zdenek-benak, 2026-11-10): a user who searches files for a text and views the
results has to type or paste the text again in every viewer window. The reporter asks for three
things in the viewer's search:

1. **Take the Find window's text.** After *Find Files* with *Containing* "test", F3 on a found file
   opens the viewer; the next F3 should search "test" at once.
2. **Remember the last term.** A viewer opened later from an ordinary panel starts with the term
   searched last, so several files can be checked for one string quickly.
3. **Select the pre-filled term.** Ctrl+F opens the find dialog with the previous term not selected;
   the user has to delete it before typing or pasting a new one.

F3 on a text file opens the **Code Viewer** plug-in, not the built-in viewer (trap recorded in 311).
Measured at `e78aaeb9` by reading:

- The Code Viewer's term is per window: each window starts with an empty term, and the plug-in is
  given nothing of the program's viewer find state when a window is opened (points 1 and 2).
- The program keeps one viewer find state (the text, Case sensitive, Whole words, Hex, Regular
  expression, the direction): the Find window copies its *Containing* text into it before it opens a
  viewer (when *Copy find text* is on), every new built-in viewer window starts from it, a closed
  built-in viewer writes its own back, and the configuration saves and loads it. It is read and
  written from several threads (the Find window's, the main thread, every viewer window's) without a
  guard; the built-in viewer's find history list is likewise changed from several threads.
- The Code Viewer's Find dialog reads at most 255 UTF-16 units of the typed term, so a longer one is
  searched cut (possibly inside a surrogate pair).
- Whether the Find dialog's pre-filled text is selected when it opens (point 3) was not measured by
  reading; the feature's hidden-desktop probe measures it on the unchanged build first.
- Plug-in interface at HEAD: 109.

## Clarifications

### Maintainer decisions

- Point 1 is done through an addition to the plug-in interface (option A of `plug-in-interface-give-plug-in-viewers-the-find-window-text`): a pair of methods appended to `CSalamanderGeneralAbstract` reads and writes the core's viewer find state (`GlobalFindDialog`: the text, Case sensitive, Whole words; Hex and Regular are reported on read). It ships in the next interface version (110 unless another feature took it first) with a contract in `specs/NNN-*/contracts/` and a `spl_vers.h` history entry. Reason: it is the only option that delivers all three points with the Case / Whole words flags, through one explicit, versioned service (2026-11-29) - binding
- The core's viewer find state is the one shared state of the built-in viewer and the Code Viewer. The Code Viewer reads it for each new window (in `ViewFile`) and writes its term and flags back after every search; the plug-in keeps no last-term store of its own, and persistence across sessions is the core's existing `VIEWER_FINDTEXT_REG`. Reason: point 2 then follows without a precedence rule between two copies, and the term carries over between both viewers (2026-11-29) - binding
- Both methods may be called from any thread: the core guards the find state with a critical section, and every core access to `GlobalFindDialog` takes it, including the built-in viewer's existing write (`src/viewer3.cpp:3695`). A text that does not fit the caller's buffer, or the core's on write, is refused, never cut (rule 097). The Code Viewer ignores a state read in Hex or Regular mode and keeps the term it has. Reason: Code Viewer windows run in their own threads, and a cut term would search for something else (2026-11-29) - binding
- The core's write method also adds the written term to `ViewerHistory`, the history list of the built-in viewer's Find dialog, the same way `CFindDialog::UpdateInternalViewerData` does (`src/finddlg1.cpp:2582`). The interface gets no separate history method. Reason: a term searched in either viewer behaves the same, and it costs one call inside the write method (2026-11-29) - binding

### Session 2026-11-29

- Q: Which interface version carries the two methods? → A: 110 - no other feature took it (the tree is at 109, feature 428) (the maintainer's decision, item Decisions)
- Q: In which encoding does the interface pass the term? → A: UTF-16 (`WCHAR`), like the other recent methods of the general interface (`GetUserDataFolderW`) and the Code Viewer's own text; the program converts to and from its UTF-8 (WTF-8) state, so a lone surrogate survives the round trip (autonomous run: rule - UTF-8 / WTF-8 names, 066)
- Q: What does the write do with Hex and Regular expression? → A: It switches both off: the term a plug-in writes is a plain text, and leaving either on would make the built-in viewer's next search look for something else (a hex string or a pattern) (autonomous run: conservative - the decision's own reason "a cut term would search for something else")
- Q: What does the write do with the search direction? → A: Nothing - the direction is the built-in viewer's own and is kept (autonomous run: conservative)
- Q: Is an empty term written? → A: No - an empty or missing term is refused; nothing was searched (autonomous run: conservative)
- Q: The Code Viewer's own term length? → A: The Code Viewer keeps the typed term whole, of any length (no fixed buffer, nothing cut); only the program's state has a limit, and a term that does not fit it is not written (the state, its history and the saved term stay as they were) while the Code Viewer still searches the whole term in its window. No message is shown: the search itself works (autonomous run: rule 097 "refuse or use a heap buffer"; conservative - no new UI string)
- Q: When does a Code Viewer window take the shared term? → A: Once, when the window is opened (the plug-in's view call); an open window keeps its own term until its user searches again (the maintainer's decision, item Decisions: "reads it for each new window")
- Q: When exactly does the Code Viewer write back? → A: Each time it starts a search with a non-empty term (Find dialog OK, F3 / Shift+F3 with a term), found or not (the maintainer's decision, item Decisions: "after every search")
- Q: Does the Markdown Viewer join? → A: No - the item's *Expected* names only the Code Viewer; the Markdown Viewer keeps its per-window find (autonomous run: conservative)
- Q: Point 3 in the built-in viewer's Find dialog? → A: Measured by the probe too; if its pre-filled text is not selected either, it is fixed here as a finding on the way (severity 4, stop-rules rule 11), otherwise left as it is (autonomous run: item *Notes*)
- Q: Is the built-in viewer's find history list guarded too? → A: Yes, by the same guard, at every place that changes it without a window of its own (the write method, the Find window's copy, configuration load / save, clearing the history) and around the list update of the built-in viewer's Find dialog; never held while a message box or another thread's window is waited for (autonomous run: decision - the write method may be called from any thread and changes that list)
- Q: Viewing a found file after a search without a *Containing* text (names only) copies the empty text into the shared state today - is that kept? → A: Yes, unchanged: the Find window's copy is the built-in viewer's existing behaviour, and a viewer opened from such a result starts empty in both viewers (autonomous run: conservative - keeps the existing behaviour for every case the item does not name)
- Q: The maintainer's decision 3 names the built-in viewer's existing write at its window's close
  (`viewer3.cpp`, `WM_DESTROY`) as one that takes the guard; review 2 showed that write puts back a term the
  window only read. Is it kept? → A: The built-in viewer's write is kept, under the guard, at the moment
  its Find dialog is confirmed - the only place its term changes - and the duplicate at the close is
  dropped: the decision's point (the built-in viewer writes the shared state, and under the guard) holds,
  and its reason ("no precedence rule between two copies", decision 2) is met (autonomous run: decision 2's
  reason; item *Expected* "the term searched last in any viewer")
- Q: Does an older program need to be handled by the Code Viewer? → A: No - the Code Viewer is built and shipped with the program and already requires the program's current interface version at load (it then requires 110) (autonomous run: rule - append-only ABI; the Code Viewer's existing version check)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - The Find window's text is searched in the Code Viewer at once (Priority: P1)

A user runs *Find Files* with *Containing* "needle" (Case sensitive and Whole words as they like),
focuses a found text file and presses F3. The Code Viewer opens; pressing F3 there searches "needle"
at once with the same Case / Whole words - no dialog, no typing.

**Why this priority**: it is the reporter's first and main request.

**Independent Test**: the probe opens a found file from the Find window in the Code Viewer and sends
F3: the caret moves to the first "needle" and no Find dialog appears.

**Acceptance Scenarios**:

1. **Given** *Copy find text* on (the default) and *Containing* "needle", **When** a found file is
   viewed with F3 and F3 is pressed in the viewer, **Then** the viewer moves to the first match of
   "needle" and shows no dialog.
2. **Given** *Containing* in Hex or Regular expression mode, **When** a found file is viewed,
   **Then** the Code Viewer does not take it (it would search something else) and starts with the
   term it would have had otherwise.
3. **Given** *Copy find text* off, **When** a found file is viewed, **Then** the Code Viewer starts
   with the term searched last (User Story 2).

---

### User Story 2 - The last term carries over to the next viewer window, in both viewers (Priority: P1)

A user searches "needle" in one Code Viewer window, closes it, and opens another file from the panel
with F3: F3 there searches "needle" at once. A term searched in the built-in viewer is the term the
next Code Viewer window starts with, and the reverse. After the program restarts, the term searched
last is offered again.

**Why this priority**: the reporter's second request; with it several files are checked for one
string without copy and paste.

**Independent Test**: the probe searches a term in one window, opens a second window from the panel
and reads its Find dialog's text; the same across the two viewers and across a restart.

**Acceptance Scenarios**:

1. **Given** a search for "haystack" in a Code Viewer window, **When** another file is opened from
   the panel in the Code Viewer, **Then** its F3 searches "haystack" at once.
2. **Given** a search for "haystack" in the Code Viewer, **When** a file is opened in the built-in
   viewer (Alt+F3) and its Find dialog opened, **Then** the dialog holds "haystack" and the term is the
   first entry of its history list.
3. **Given** a search for "other" in the built-in viewer (its window still open, or closed),
   **When** a file is opened in the Code Viewer, **Then** its Find dialog holds "other".
4. **Given** a Code Viewer search for a term, **When** the program is closed and started again,
   **Then** the next Code Viewer window starts with that term.
5. **Given** a term whose program form does not fit the program's state (more than 200 UTF-8 bytes),
   **When** the Code Viewer searches it, **Then** it is searched whole in that window, and the shared
   state keeps the previous term (it is never cut).

---

### User Story 3 - The pre-filled term is selected when the Find dialog opens (Priority: P2)

A user presses Ctrl+F in a Code Viewer window that already holds a term: the dialog opens with the
whole term selected, so typing or pasting replaces it.

**Why this priority**: the reporter's third request; a small convenience on every new search.

**Independent Test**: the probe opens the dialog and reads the edit's text and selection range.

**Acceptance Scenarios**:

1. **Given** a window holding "needle", **When** Ctrl+F opens the Find dialog, **Then** the edit
   holds "needle" and its selection covers it whole (0 to 6).
2. **Given** an empty term, **When** the dialog opens, **Then** the edit is empty and focused.

### Edge Cases

- A term of more than 255 UTF-16 units typed or pasted into the Code Viewer's Find dialog is searched
  whole (never cut, also not inside a surrogate pair).
- A term whose UTF-8 form is longer than the program's state (200 bytes) is refused by the write: the
  state, the history and the saved term stay as they were.
- A caller's buffer too small for the state's text: the read refuses (FALSE, empty text), never a cut
  text.
- Two viewer windows of different threads searching at the same moment: the state holds one whole
  term with its own flags, never a mix of two.
- A term holding a lone surrogate: written and read back unchanged (WTF-8).
- A built-in viewer window opened before a Code Viewer search and closed after it: the shared term
  stays the Code Viewer's (review 2 - the window writes only a term confirmed in its own Find dialog,
  at that moment, no longer its whole copy when it closes).
- An empty state (fresh configuration, or a Find window result viewed after a search without
  *Containing*): a new Code Viewer window starts empty; F3 opens the dialog, as today.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The plug-in interface MUST gain, appended at the end of the general interface and in
  interface version 110, one method that reads the program's viewer find state (the text as UTF-16,
  Case sensitive, Whole words, Hex, Regular expression) and one that writes it (text, Case sensitive,
  Whole words), with a contract in `specs/432-viewer-find-state/contracts/` and a history entry in the
  interface version header. Older plug-ins keep loading unchanged.
- **FR-002**: Both methods MUST be callable from any thread; the program MUST guard its viewer find
  state with one critical section taken by every access of the program (the Find window's copy, a new
  built-in viewer window's start, the built-in viewer's write, the configuration save and load).
- **FR-003**: The read MUST refuse (return FALSE, an empty text) when the caller's buffer cannot hold
  the whole text; it never returns a cut text.
- **FR-004**: The write MUST refuse (return FALSE, nothing changed) a missing or empty text and a text
  whose program form does not fit the program's state; it never stores a cut text. On success it MUST
  store the text, Case sensitive and Whole words, switch Hex and Regular expression off, keep the
  direction, and add the text to the built-in viewer's find history list as the Find window's copy
  does.
- **FR-005**: The built-in viewer's find history list MUST be changed under the same guard wherever
  the program changes it.
- **FR-005a** (reviews 1 and 2): A new term confirmed in the built-in viewer's Find dialog MUST become
  the shared state at once, and a closing built-in viewer window MUST NOT write its copy back (it
  would put back a term it only read over a later search in another viewer), so "the term searched
  last in any viewer" holds while a built-in viewer window stays open and after it closes.
- **FR-006**: Each new Code Viewer window MUST start with the program's viewer find state read when
  the window is opened (text, Case sensitive, Whole words) - unless that state is in Hex or Regular
  expression mode, or cannot be read, in which case it starts as before (empty).
- **FR-007**: The Code Viewer MUST write its term and its Case / Whole words back to the program each
  time it starts a search with a non-empty term.
- **FR-008**: The Code Viewer MUST keep the typed term whole, of any length, and search it whole.
- **FR-009**: The Code Viewer's Find dialog MUST open with its pre-filled term selected whole and the
  edit focused.
- **FR-010**: The plug-in keeps no term store of its own; persistence across sessions is the
  program's existing saved viewer find text.
- **FR-011**: The pure rules (the flags, the fit checks of read and write, which read state a new
  window takes) MUST be in a header under `src/common/` with `saltests` checks, including the
  refusal of a text that does not fit.
- **FR-012**: A hidden-desktop probe MUST check: F3 in a fresh Code Viewer window opened from the Find
  window searches the *Containing* term; a window opened from a panel starts with the last term (also
  across the two viewers and a restart); the Find dialog's selection covers the whole text; a term
  that does not fit the program's state is not stored cut.

### Key Entities

- **Viewer find state**: the program's one find setting shared by its viewers - the text (UTF-8,
  at most 200 bytes), Case sensitive, Whole words, Hex, Regular expression, the direction; saved in
  the configuration.
- **Viewer find history**: the list of recent terms shown in the built-in viewer's Find dialog.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: From the Find window to the first match in the Code Viewer takes two key presses (F3,
  F3) and no typing.
- **SC-002**: Checking a second, third ... file for the same term from the panel takes F3, F3 per
  file and no typing or pasting.
- **SC-003**: A new term in an already used Find dialog is entered by typing or one paste, with no
  deleting first.
- **SC-004**: No term is ever stored or searched cut: every probe row with an over-long term shows the
  whole term searched in the window and the previous term kept in the shared state.

## Assumptions

- Assumption (autonomous run): F3 (the panel's View) opens a `.txt` / source file in the Code Viewer
  in the default configuration (311's trap); the probe asserts the window class.
- Assumption (autonomous run): the caret position shown in the Code Viewer's status bar after a search
  is the observable of a found match (the highlight lives in the WebView2 page, not readable from
  outside).
- Assumption (autonomous run): the Code Viewer's existing requirement of the program's current
  interface version at load covers the version check of the new methods.
- Out of scope: the Markdown Viewer and other plug-in viewers (they may use the methods later).
