# Feature Specification: Tree view mode in the panel (Alt+1)

**Feature Branch**: `454-panel-tree-view`
**Created**: 2026-12-05
**Status**: Draft
**Input**: User description (translated from Czech): "Thorough analysis, in-depth preparation and then
the design and implementation of a new kind of file display in the panel, bound to Alt+1 - a tree
view. The goal is to show the file structure as a tree, essentially like the project tree of an IDE
such as Visual Studio Code. Several independent agents analyse the feature and their results are
consolidated into one conclusion. For a panel I want to be able to change the 'root' folder - the
starting folder the tree is rooted at - so I can use it as a project view, a kind of IDE substitute.
The indentation per level is 4 characters by default - wider than in Visual Studio Code, where it is
too cramped. That, like many other things, is configurable."

**Analysis**: four independent reports in `research/`, consolidated in [research.md](research.md).
The view slot Alt+1 opens has been reserved for a tree since the program's origins ("Reserved" in
Configuration > Views) and has never worked; this feature fills it.

## Clarifications

### Session 2026-12-05

The maintainer allowed more than five questions for this feature ("as many as needed").

- Q: May a selection in the Tree view span several folders, and what do copy, move and delete then do? → A: No - a selection is confined to one folder; selecting in another folder clears the previous selection. Cross-folder selection is a later feature.
- Q: Where do a new folder (F7), a new file, pasted items and items dropped onto empty space go in the Tree view (and the F5/F6 target when the other panel is a tree)? → A: Into the focused folder when the focus is on a folder row; next to the focused file (its folder) when the focus is on a file row (VS Code rule); the dialog names the folder.
- Q: What do Enter and a double-click on a folder do in the Tree view? → A: Expand / collapse it; "going into" a folder (making it the root) is Ctrl+PgDn or *Set as tree root*.
- Q: Can the root be pinned so that only *Set as tree root* moves it? → A: No - the root changes freely: Ctrl+PgDn moves it down, Backspace on a top-level row one level up, Alt+Left returns it; no pinning.
- Q: What happens when the user goes to a path outside the root? → A: The tree re-roots there and stays in the Tree view; a history entry is added and Alt+Left returns the previous root with its expansion.
- Q: Is the root and expansion remembered per tab or only per panel? → A: Per tab - each tab keeps its own root, expansion and focused row, restored on a tab switch and after a restart.
- Q: What do the directory line and the window title show in the Tree view? → A: The root; the information line below the panel shows the focused item's path relative to the root (e.g. `src\app\main.cpp`).
- Q: What do Enter and a double-click on an archive row do in the Tree view? → A: Open it as today: the panel enters the archive and shows it in Detailed; Backspace from the archive's top or Alt+Left returns the tree with its root, expansion and the focus on the archive.
- Q: Which columns does the Tree view show by default? → A: The name only (like VS Code and Brief); other columns can be enabled on the Views page.
- Q: Are indent guides drawn by default? → A: Yes, always, faint in the scheme's colours; the focused row's branch is drawn more strongly.
- Q: What does the folder expander look like? → A: Chevrons (› collapsed, ⌄ expanded) in both icon sets, drawn in the scheme's text colour (the Classic set gets the chevrons too - a new element, not a restyle of an existing one).
- Q: Does the tree hide anything by default through exclusion masks? → A: No - the masks are empty by default; hidden items follow the hidden-files setting.
- Q: Do stored roots and expanded folders follow *Save history* and *Clear History*? → A: The root is stored always, like the panel path today; the list of expanded folders is stored only while *Save history* is on, and *Clear History* erases the stored lists (what is expanded right now stays); `PRIVACY.md` describes both.
- Q: What does quick search search in the Tree view? → A: The loaded (expanded) rows; a match keeps its parent folders visible; collapsed content is not searched (Find covers it).
- Q: What does Ctrl+Enter insert into the command line in the Tree view? → A: The focused item's path relative to the root (the command line's working folder is the root).
- Q: How does Compare directories behave when a panel is in the Tree view? → A: It is disabled; the user switches to another view to compare.
- Q: Which keys expand a folder with all its subfolders and collapse it with everything below? → A: Alt+Shift+Right / Alt+Shift+Left (on a top-level row Alt+Shift+Left collapses the whole tree); Alt+click on a chevron expands recursively; Num * keeps "invert selection".
- Q: Where does a recursive expansion stop? → A: After 5,000 new rows (configurable), with a notice that the tree is not fully expanded; Esc stops it at any time.
- Q: When a tab returns to a root it showed before, is that root's expansion restored? → A: Yes - each tab remembers expansion and focus for its last 10 roots; the oldest root is forgotten whole.
- Q: Where do the tree options live in Configuration? → A: On a new page "Tree View" in the Configuration tree (under the panel/view pages); the remembered last-opened page is remapped so it keeps pointing at the same page.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - See a folder as an expandable tree (Priority: P1)

The user presses Alt+1 in a panel showing a folder on disk. The panel switches to the *Tree* view:
the folder's subfolders and files appear as rows, folders first; each folder row carries an expander.
The user opens and closes folders with the keyboard or the mouse and moves through the rows; each
deeper level is indented by 4 characters, with faint indent guides that make the levels easy to
follow. Alt+2 (or any other view) returns the panel to its classic display.

**Why this priority**: it is the feature itself; everything else builds on it.

**Independent Test**: on a folder with three nested levels, press Alt+1, expand and collapse folders
with Right/Left, Enter and a mouse click on the expander; check the indentation at 100 % and 150 %
display scaling; press Alt+2 and Alt+1 again.

**Acceptance Scenarios**:

1. **Given** a panel showing `C:\proj` in Detailed view, **When** the user presses Alt+1, **Then** the
   panel shows the children of `C:\proj` as tree rows (folders first, then files, each group in the
   panel's sort order), none expanded on first use, the title and directory line still show `C:\proj`.
2. **Given** the focus on a collapsed folder row, **When** the user presses Right, Enter, or clicks the
   expander, **Then** the folder's children appear below it, one level deeper; **When** the user then
   presses Left (or Enter) on that folder, **Then** they disappear again.
3. **Given** the focus on a row inside an expanded folder, **When** the user presses Left, **Then** the
   focus moves to the parent folder's row.
4. **Given** the default settings, **When** a folder at depth 2 is shown, **Then** its name starts
   4 average characters of the panel font further right than its parent's name, at every display
   scaling.
5. **Given** a file row, **When** the user presses Enter or double-clicks it, **Then** the file opens
   exactly as it would in the classic views.
6. **Given** a folder row, **When** the user presses Alt+Shift+Right, **Then** it expands with all its
   subfolders down to the configured limit, never through a link or junction, and Esc stops it;
   **When** the user presses Alt+Shift+Left, **Then** the folder and everything below collapse (on a
   row directly under the root: the whole tree; on a nested file or collapsed folder: its folder).

---

### User Story 2 - Work with files in the tree safely (Priority: P1)

The user works in the tree as in any panel: views (F3), edits (F4), renames (Shift+F6), copies (F5),
moves (F6), deletes (F8/Delete), selects items, uses the context menu, drags and drops. Every command
acts on exactly the item it shows, in its own folder - even when a file of the same name exists
elsewhere in the tree, for example at the root.

**Why this priority**: a tree whose commands could hit the wrong file is worse than no tree; the
analysis ranks this the top risk of the feature.

**Independent Test**: a root with `README.md` and `docs\README.md`; with `docs` expanded, delete,
rename and edit `docs\README.md`; the root's `README.md` stays untouched in every case.

**Acceptance Scenarios**:

1. **Given** `README.md` at the root and `docs\README.md` shown in the expanded `docs`, **When** the
   user deletes the nested row, **Then** only `docs\README.md` is deleted and the confirmation names it.
2. **Given** the same tree, **When** the user renames or edits the nested row, **Then** only the nested
   file is renamed or opened.
3. **Given** selected items, **When** the user copies or moves them to the other panel, **Then** the
   operation, its confirmations and all existing safety checks behave as in the classic views for the
   same items.
4. **Given** selected items in a folder, **When** the user collapses that folder, **Then** the selection
   inside it is cleared, so no command can act on items the user cannot see.
5. **Given** the focus on a row, **When** the user creates a new folder (F7) or a new file, pastes, or
   drops items onto empty space, **Then** the item is created inside the focused folder if the focus is
   on a folder row, or in the focused file's folder if it is on a file row, and the dialog names that
   folder.
6. **Given** items selected in folder `src`, **When** the user selects an item in folder `docs`,
   **Then** the selection in `src` is cleared, so a copy, move or delete always has one source folder.
7. **Given** a folder row, **When** the user drops files onto it, **Then** they go into that folder.

---

### User Story 3 - A project root that stays where I put it (Priority: P2)

The user uses a panel as a project explorer: the tree is rooted at the project folder, stays rooted
there while they work inside it, and comes back the same - root, expanded folders, focused row - after
switching views, switching tabs or restarting the program. The user can re-root the tree at any
folder and step the root up.

**Why this priority**: it turns the tree from a display into the "IDE substitute" the maintainer asked
for; it needs Story 1 first.

**Independent Test**: root the tree at a project folder, expand three folders, focus a file deep
inside, restart the program, check that the panel opens in Tree with the same root, expansion and
focus; then re-root at a subfolder and step back up.

**Acceptance Scenarios**:

1. **Given** the focus on a folder row, **When** the user presses Ctrl+PgDn or chooses *Set as tree
   root*, **Then** that folder becomes the root (title, directory line and history show it).
2. **Given** the focus on a top-level row, **When** the user presses Backspace or Ctrl+PgUp, **Then** the
   root moves one level up and the previous root appears expanded with the focus on it.
3. **Given** a tree with folders expanded, **When** the user switches to another view and back, to
   another tab and back, or restarts the program, **Then** the same root, expanded folders and focused
   row are restored.
4. **Given** a tree rooted at `C:\proj`, **When** the user goes to `C:\proj\src\util` by any route
   (Change Directory, a hot path, history, Find's "focus", the directory line), **Then** the tree stays
   rooted at `C:\proj`, expands `src` and `util` and focuses `util`.
5. **Given** a tree rooted at `C:\proj`, **When** the user goes to a path outside it (`D:\other`),
   **Then** the tree re-roots at `D:\other` and Back (Alt+Left) returns to `C:\proj` with its expansion.
6. **Given** each panel and each tab, **When** the user roots them at different folders, **Then** each
   keeps its own root and expansion.

---

### User Story 4 - The tree keeps up with changes (Priority: P2)

Files appear, disappear and get renamed - by the user, a build, a version-control tool. The tree
shows the change in the root and in every expanded folder without the user asking, and keeps the
focused row, the scroll position, the expansion and the selection.

**Why this priority**: a project view that goes stale misleads; it needs Story 1.

**Independent Test**: with three folders expanded, create, rename and delete files in the root and
in the expanded folders from outside the program; each change shows up and the focus stays.

**Acceptance Scenarios**:

1. **Given** an expanded folder, **When** a file is created in it by another program, **Then** the row
   appears within the tree's refresh pause (about a second; up to ten when reading the tree takes
   long, SC-007), and the focused row and scroll position stay.
2. **Given** the focused row, **When** its file is deleted from outside, **Then** the focus moves to
   the next sibling, or the sibling before it at the folder's end, or to the parent folder if the folder
   is now empty.
3. **Given** an expanded folder, **When** it is deleted from outside, **Then** its rows disappear; its
   remembered expansion is forgotten.

---

### User Story 5 - Configure the tree (Priority: P3)

The user opens Configuration and adjusts the tree: indentation per level (characters), indent guides,
whether expansion is remembered, the limit of a recursive expansion, and exclusion masks (for example
`node_modules;.git;bin;obj`) with a quick toggle that shows excluded items. The Tree view's columns are
chosen on the Views page like those of any other view.

**Why this priority**: the defaults work; configuration refines them.

**Independent Test**: change the indentation to 2 and to 8, switch guides off, add `node_modules` to
the exclusion masks; the open tree follows each change.

**Acceptance Scenarios**:

1. **Given** the Configuration dialog, **When** the user sets the indentation to 8 characters, **Then**
   every level of an open tree is indented by 8 average characters.
2. **Given** an exclusion mask `node_modules`, **When** the tree shows a folder containing
   `node_modules`, **Then** that row is not shown; **When** the user turns on *Show excluded items*,
   **Then** it is shown.
3. **Given** the Views page, **When** the user enables the Size and Date columns for the Tree view,
   **Then** the tree shows them for every row.

---

### Edge Cases

- **Archives and plug-in file systems** (ZIP, FTP, SFTP, Registry, Network): the panel shows them in
  Detailed while it keeps Tree as its chosen view; returning to a disk path restores the tree with its
  root and expansion. Alt+1 there shows no error (since feature 565 a message says that the view is not supported there). A plug-in cannot switch a panel into Tree.
- **Junctions, symbolic links, cycles**: a link folder expands only when the user expands it
  explicitly; recursive expansion and the restore at start never follow one. A folder that leads back
  to one of its ancestors is shown but cannot be expanded.
- **Huge folders** (a folder with 100,000 entries, a `node_modules` tree): expanding stays responsive
  and can be interrupted; a recursive expansion stops at its limit with a message.
- **Unreadable folder** (access denied, offline network share): its row shows a marker and the reason
  on demand; no message box for each such folder, none during a restore at start.
- **Root disappears** (removed drive, deleted folder): the panel falls back the way it does today when
  its folder disappears; at start a missing root never blocks the program.
- **Deep and long paths**: names are never cut; horizontal scrolling reaches them; a path the program
  cannot handle is refused, never shortened - a command on it gives the existing "path too long"
  message, and a folder whose content lies deeper than the tree can name below its root is marked on
  its row ("too deep below the root" on the information line) instead of expanding (review round 8).
- **Same name twice** (`D` and `d` in a case-sensitive folder, `README.md` at several levels): each row
  is its own item for every command, selection and focus restore.
- **Quick search** while rows are expanded: it searches the loaded rows and keeps a match's parent
  folders visible; expanding, collapsing or a refresh during a search never crashes or leaves the
  panel acting on hidden rows.
- **Hidden and system files**, the panel's filter and highlighting apply on every level as in the
  classic views.
- **Compare directories** is not available in Tree (menu item disabled); the user switches to another
  view to compare.
- **Command line**: its working folder is the root; inserting the focused item's name inserts its path
  relative to the root, so a typed command acts on the right file.
- **An older version** opening a configuration written by this one shows the panels in Detailed with no
  error; a configuration from 0.4.0 or earlier opens unchanged. Back in this version after 0.4.0 ran
  (test phase G4): the active tab of each panel comes back in the Tree view with its root and
  expansion; 0.4.0 rewrites the inactive tabs' keys without the tree's values, so they come back in
  Detailed; a panel 0.4.0 left in Detailed (its own choice, stored only as the classic view) comes back
  in the Tree view, as the two stored values cannot tell that apart.
- **Dark theme, both icon sets, 100-200 % scaling**: expanders and guides follow the scheme colours;
  the chevrons are the same in both icon sets; nothing existing in the Classic set is restyled.

## Requirements *(mandatory)*

### Functional Requirements

**Activation and availability**

- **FR-001**: Alt+1 MUST switch the active panel to the Tree view; the View menu, the toolbar's view
  drop-down and view cycling with Alt + mouse wheel MUST offer it; the view MUST be named "Tree" in
  every shipped language (no longer "Reserved").
- **FR-002**: The Tree view MUST be remembered per panel and per tab like the other views, across
  restarts.
- **FR-003**: The Tree view MUST be available on disk locations (local, removable, network). In
  archives and plug-in file systems the panel MUST show the Detailed view while keeping Tree as its
  chosen view, and MUST return to the tree, with its root and expansion, on a disk location.
- **FR-004**: A plug-in MUST NOT be able to switch a panel into Tree; existing plug-ins MUST keep
  working unchanged in panels that show the Tree view.

**Display**

- **FR-005**: The tree MUST show the root's children, folders before files, each group in the panel's
  current sort order, applied within each folder; a folder's children appear directly below it.
- **FR-006**: Each level MUST be indented by a configurable number of characters (default **4**,
  range 1-12), measured in the average character width of the panel's font, so that it follows the
  font and the display scaling; it MUST never be narrower than one small icon.
- **FR-007**: Folder rows MUST show a chevron expander (› collapsed, ⌄ expanded) in the scheme's text
  colour, the same in both icon sets; a folder with nothing the tree would show (hidden, filtered and excluded items do not count) shows none - on a local volume known before the folder is first opened (looked into in the background; a folder found empty is looked at again every second while it is on the screen (one full of items the tree hides, every 5 seconds), so a file created in it brings the chevron back; a folder that becomes empty keeps its chevron until it is opened), on a share or a CD once it was opened (looking in there could stall the panel). Indent guides MUST be
  shown by default - faint, in the scheme's colours, the focused row's branch more strongly - and can
  be switched off.
- **FR-008**: Rows MUST show the same icons, highlighting, selection colours and quick-search marking
  as the classic views, in the light and Dark themes and with both icon sets.
- **FR-009**: The Tree view's columns MUST be configurable on the Views page like those of other
  views; the default MUST be the name only.
- **FR-010**: Names MUST never be cut; long or deep rows MUST be reachable by horizontal scrolling.
- **FR-011**: Hidden/system file display, the panel filter and exclusion masks (FR-040) MUST apply on
  every level.

**Expanding and collapsing**

- **FR-012**: The user MUST be able to expand and collapse a folder with Right/Left, Enter, a
  double-click and a click on its expander; Right on an expanded folder moves to its first child, Left
  on a collapsed folder or a file moves to its parent row.
- **FR-013**: Alt+Shift+Right and Alt+click on a chevron MUST expand a folder with all its subfolders,
  stopping after a configurable number of new rows (default 5,000) with a notice that the tree is not
  fully expanded (the limit is checked between folders: the folder in which it is reached is shown
  whole, never cut, and the notice gives the rows added), and Esc MUST stop it at any time; Alt+Shift+Left MUST collapse a folder and
  everything below it (on a nested file or collapsed folder: its folder), and on a top-level row - a
  file or a folder, expanded or not - the whole tree. Num * keeps its selection meaning.
- **FR-014**: A folder's content MUST be read only when the folder is expanded; expanding a large
  folder MUST keep the program responsive.
- **FR-015**: Link and junction folders MUST expand only on an explicit user action on that folder,
  never by recursive expansion or a restore; a folder leading back to one of its ancestors MUST NOT be
  expandable.
- **FR-016**: A folder that cannot be read MUST show a marker on its row and MUST NOT raise a message
  box per folder.
- **FR-017**: All other keys MUST keep their meaning from the classic views (Space/Insert/Num
  selection keys, Ctrl+Left/Right scrolling, Alt+arrows, history, Ctrl+Shift+Left/Right).

**Root**

- **FR-018**: The root MUST be the folder the panel showed when the Tree view was chosen; the title,
  the directory line, history and the saved panel location MUST show the root; expanding and
  collapsing MUST NOT change them or add history. The information line below the panel MUST show the
  focused item's path relative to the root.
- **FR-019**: Ctrl+PgDn and a *Set as tree root* command on a folder row MUST re-root the tree there
  (with *Browser-like tab shortcuts* on, Ctrl+PgDn and Ctrl+PgUp switch tabs as everywhere; the command
  is in the view lists of the Left and Right menus and the Views button).
- **FR-020**: Backspace and Ctrl+PgUp MUST move the focus to the parent row; on a top-level row they
  MUST re-root one level up, with the previous root expanded and focused (a previous root that is a
  link or junction folder is focused and stays collapsed: FR-015 - going up is no action on it).
- **FR-021**: Going to a path inside the root (Change Directory, hot paths, history, Find's focus,
  the directory line, drive menu) MUST expand the folders down to it and focus it without re-rooting;
  a path outside the root MUST re-root there, keep the Tree view and add a history entry; Alt+Left
  MUST return the previous root with its expansion (while remembering is on, FR-040 - see
  Assumptions). If the user stops reading a folder on the way (Esc), the root stays and the folder
  reached keeps the focus. A folder the tree does not show (hidden or system while those are hidden,
  or excluded by the masks, FR-011) cannot be revealed: going there re-roots as a path outside the
  root does, and Alt+Left returns (review 12); Backspace from a root the tree would not show in its
  parent re-roots one level up without the old root's row.
- **FR-023**: Enter or a double-click on an archive row MUST open the archive as in the classic views
  (shown in Detailed, FR-003); leaving the archive (Backspace at its top, Alt+Left) MUST return the
  tree with its root, expansion (while remembering is on) and the focus on the archive row.
- **FR-022**: Each panel and each tab MUST keep its own root and expansion, restored after a view
  switch, a tab switch and a restart (the expansion only while remembering is on, FR-040, and across a
  restart only while *Save history* is on too, FR-042), together with the focused row. Each tab MUST remember
  expansion and focus for its last 10 roots and restore them when it returns to one of them (Alt+Left,
  a hot path, re-rooting); the oldest root is forgotten whole.

**Commands**

- **FR-030**: Every command (open, view, edit, rename, copy, move, delete, attributes, pack, context
  menu, drag and drop, clipboard, user menu, plug-in commands) MUST act on exactly the items shown, at
  their own full location; it MUST NEVER act on a same-named item in another folder. Where a command
  cannot be made correct for a Tree row it MUST refuse, never guess.
- **FR-031**: All existing safety checks and confirmations (link scan before a move, "safe to delete"
  checks, same-file identity, overwrite confirmations) MUST apply to Tree rows as in the classic views.
- **FR-032**: A selection MUST be confined to one folder: selecting an item (keyboard, mouse, range,
  mask selection) in another folder MUST clear the previous selection, and a range MUST NOT extend
  beyond the anchor's folder; collapsing a folder MUST clear the selection inside it. Without a
  selection, commands act on the focused row.
- **FR-033**: New folders, new files, pasted items and items dropped onto empty space MUST go into the
  focused folder when the focus is on a folder row, and into the focused file's folder when it is on a
  file row (the root when the tree is empty); when the other panel is a tree, its target for copy and
  move MUST follow the same rule; the dialog MUST name the folder when it is below the root (at the
  root the prompt is the classic one - the root is the panel's path, shown in its title). A new folder or file created inside
  a collapsed folder MUST expand that folder and get the focus.
- **FR-034**: Items dropped onto a folder row MUST go into that folder.
- **FR-035**: The command line's working folder MUST be the root; inserting the focused name MUST
  insert its path relative to the root; user-menu variables MUST give each item's real path.
- **FR-036**: Compare directories MUST be disabled in Tree.
- **FR-037**: Quick search MUST search the loaded rows, keep the parent folders of a match visible,
  and end or adapt safely on expand, collapse, refresh and re-root.

**Keeping up with changes**

- **FR-038**: Changes in the root and in every expanded folder MUST appear automatically, as changes
  appear in the classic views today (while folders are expanded, at most one refresh per pause of at
  least a second - see Assumptions); focus, scroll position, expansion and selection MUST be kept by
  path (a removed focused row passes focus to its next sibling, else the one before it, else its
  parent). An expanded folder a refresh cannot read is shown collapsed with the FR-016 marker and is
  read again by the next refresh with what was expanded below it (review 13); the user's Esc during
  that read, a collapse of a folder above it, or the user's own attempt to expand it (also a
  recursive expansion; a success shows the folders inside it collapsed) gives that expansion up; a
  reveal through it (a change of directory, Find's Focus, the return from an archive) is no such
  attempt - the folders below it come back with the next refresh; a folder too deep below the root
  is never kept so (review 14/15/16/17). The user's Esc during a refresh stops the whole refresh: the
  folder being read and the expanded folders not read yet are shown collapsed (they are not retried -
  on a share that stopped answering each of them would hang the next refresh again; test phase G3).

**Configuration, compatibility, privacy**

- **FR-040**: A new Configuration page "Tree View" MUST offer: indentation per level (characters,
  default 4, 1-12), indent guides on/off (default on), remember expanded folders on/off (default on),
  recursive-expansion limit (rows, default 5,000), exclusion masks (default empty) and a *Show excluded
  items* toggle also reachable from the View menu. Adding the page MUST NOT change which page the
  dialog reopens at for an existing configuration.
- **FR-041**: A configuration from 0.4.0 or earlier MUST open unchanged; a configuration written by
  this version MUST open in 0.4.0 without an error (panels in Detailed).
- **FR-042**: The stored roots and expanded folders MUST live in the program's configuration (the
  portable edition's own storage when portable) and MUST be described in the privacy statement in the
  same change. The root MUST be stored always, like the panel path; the expanded folders MUST be stored
  only while *Save history* is on, and *Clear History* MUST erase the stored expanded folders of every
  panel and tab (the expansion currently on screen stays).
- **FR-043**: Every new or changed text MUST be translated into all enabled languages; the help pages
  for views and keys and the changelog MUST describe the Tree view.
- **FR-044**: The whole Tree view MUST be usable with the keyboard alone.

### Key Entities

- **Tree root**: the folder a tree starts at; one per tab of each panel; equal to the panel's location
  while the Tree view is shown.
- **Tree row**: one visible item - folder or file - with its depth, its own folder, and for a folder
  whether it is expanded, empty, unreadable, a link, or excluded.
- **Expansion state**: the set of expanded folders and the focused row of a root, kept relative to the
  root; each tab keeps it for its last 10 roots; bounded in size, an entry that does not fit is
  dropped whole; stored only while *Save history* is on.
- **Tree options**: indentation (characters), guides, remember expansion, recursive limit, exclusion
  masks, show-excluded toggle.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Pressing Alt+1 on a local folder of 5,000 entries shows the tree in under 1 second;
  expanding a folder of 10,000 entries shows its rows in under 2 seconds; a longer read shows the
  wait window after a second, and Esc there stops it. Measured by a person on the release build
  (manual checks owed before the next release).
- **SC-002**: With default settings, each level is indented by 4 average characters of the panel font
  (within 1 pixel) at 100 %, 150 % and 200 % display scaling (100 % by the probe; 150 % and 200 % by a
  person).
- **SC-003**: In a test tree where every nested file has a same-named twin at the root, delete, rename,
  edit, move and the command line on nested rows leave every twin untouched - zero wrong-file
  operations.
- **SC-004**: After a restart, 100 % of panels and tabs left in Tree reopen with the same root,
  expanded folders and focused row (when remembering and *Save history* are on and the folders exist);
  after *Clear History* no expanded folder of a root other than the ones on screen remains in the
  configuration (what is expanded right now stays and is saved again, as clarified).
- **SC-005**: Going to a path inside the root reveals and focuses it in one step, without re-rooting.
- **SC-006**: A recursive expansion on a tree containing a junction cycle ends; on a tree of 100,000
  items it stops at its limit, and Esc stops it within 1 second (the cycle and the limit by the
  probe, R10 and R59; the 100,000 items and the second by a person).
- **SC-007**: A file created, renamed or deleted from outside in an expanded folder shows up in the
  tree within about a second (at most the refresh pause: 1 s, or twice as long as reading the tree
  takes, up to 2 minutes - review 17), with the focus kept.
- **SC-008**: Every existing view, plug-in and saved configuration behaves as before the feature
  (existing tests and probes pass; a 0.4.0 configuration opens unchanged; 0.4.0 opens the new one).

## Assumptions

- The Tree view uses the panel's existing look (header, columns, scrolling, themes); "name only" is
  its default column set, like Brief, so no stored configuration needs migrating.
- Disk locations only in this version; archive trees, plug-in file system trees, sticky parent rows,
  compact single-child folder chains, `.gitignore` awareness, quick-open, linked panels and a
  folders-only tree are later features (research.md section 7).
- Contested points and details were settled in the `/speckit-clarify` session of 2026-12-05
  (section *Clarifications*); the mechanism behind FR-030 is the plan's decision (research.md 3.1).
- Enter and double-click on a folder expand and collapse it (confirmed in clarify); "go into" a
  folder is Ctrl+PgDn, which re-roots.
- "4 characters" means four times the average character width of the font the panel draws with.
- Indent guides are on by default; exclusion masks are empty by default - a file manager hides nothing
  on its own (`.git` is already hidden by its attribute and follows the hidden-files setting); both
  confirmed in clarify.
- The root changes only by explicit actions (re-root commands, Backspace at the top, navigation
  outside it); there is no pinned root (confirmed in clarify).
- The tree keeps the `..` row at the top: it goes one level up like Backspace at the top level
  (research.md D3).
- Tree is a view of a disk: in an archive or on a plug-in file system the panel shows Detailed while
  Tree stays chosen, and returns to the tree on the disk; plug-ins never see a tree (research.md D2).
- The drag box (selecting with a rectangle dragged with the mouse) does not start in a tree: it would
  span folders, and a selection stays in one folder (research.md D10).
- Back / Forward (Alt+Left / Alt+Right) walk the panel's history, which holds roots only (FR-018): each
  step re-roots, also to a root below the current one. "History" in FR-021 is the directory history
  (Alt+F12), which reveals a folder below the root (review round 2).
- With *Remember expanded folders* off a root opens collapsed every time it is shown again: after a
  tab switch, a view switch, leaving an archive and Alt+Left too; turning the option off forgets the
  remembered roots of every tab at once (review rounds 2 and 8).
- Screen readers are not supported by the panel today and are not added here; keyboard-only use is.
- Automatic refresh behaves at least as well as the classic panel's does today; a refresh may take
  longer on network shares, as it does today. A tree re-reads every expanded folder on a refresh, so
  while folders are expanded it waits at least a second between two refreshes (up to ten when the
  reads take long) - a build writing thousands of files does not keep the panel busy (review rounds 3,
  4 and 8).
- Reading a folder runs while the program waits, as the classic views read a folder; a read longer
  than a second shows the wait window, where Esc stops it (review round 7).
