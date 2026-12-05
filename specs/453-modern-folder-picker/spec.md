# Feature Specification: The modern Windows folder picker for every *Browse* for a folder; the Change Directory dialog without its hint link

**Feature Branch**: `453-modern-folder-picker`
**Created**: 2026-12-05
**Status**: Draft
**Input**: Backlog item `modern-folder-picker` (`backlog/items/modern-folder-picker/desc.md`) - implement exactly what it describes. The maintainer's request (2026-12-05, Czech): the folder picker opened from Change Directory shows a garbled Czech title and stays light in Dark mode - replace it completely with the modern standard Windows folder picker (like `attachments/03-modern-dialog.png`); remove the clickable, cut "Nápověda k..." text of the Change Directory dialog entirely. From backlog item modern-folder-picker.

## How to read this specification

- **What it is.** Two changes the user sees:
  1. **Every *Browse* for a folder** of the program opens the modern Windows folder picker - the
     same kind of window as the standard *Open* dialog of other programs (address bar,
     navigation pane, folder list, search, resizable) in its *pick a folder* form - instead of
     the old small tree dialog. Routes: Change Directory (Shift+F7) -> the folder button ->
     *Browse* (Ctrl+B) and every other dialog with the same folder button (Copy / Move target,
     Pack, Unpack, new file, ...), the Change Drive menu's network entry (left / right panel,
     drive bar), Find's *Browse*, the User Menu editor, the drive settings (*If path is
     inaccessible go to*), the archive update dialog's *Copy Selected To*, the *Browse* of an
     external command's parameters, and the plug-ins (the core service `GetTargetDirectory`
     used by FTP / Undelete / PictView / Automation, and the plug-ins' own helper
     `SplBrowseForFolderU8` used by PictView, UnCAB and Undelete).
  2. **The Change Directory dialog** loses the dotted "path hints" hyperlink under the path
     field (cut in Czech to "nápověda k").
- **What was measured at `c9571a26`** (probe `mfp453_probe.ps1` on the hidden desktop, Debug
  build; record in `fix-log.md`):
  - Czech UI, Change Directory caption "Změnit adresář"; the picker's title reads
    "ZmÄ›nit adresĂˇĹ™": the caption is read as UTF-8 and set with the code-page call
    (`SetWindowText`) in the old dialog's callback.
  - The picker is the old `SHBrowseForFolder` tree in every route (no folder field to type a
    name, no address bar).
  - The Change Directory dialog holds control 457 "path hints".
  - A start folder that does not exist leaves the picker at another folder; OK then did not
    change the field.
- **What does not change**: what a caller gets back (a file-system folder as UTF-8 for the
  core, the code-page form for plug-ins through `GetTargetDirectory` - feature 069), the
  refusal of a folder whose path does not fit the caller's buffer ("The path specified is too
  long.", feature 286), the resolution of a picked network location (folder shortcut) to its
  target (features 121, 286, 304), the plug-in interface (no new or changed function).

## Clarifications

### Maintainer decisions

- Replace the folder picker completely with the modern standard Windows folder picker (like the Open dialog of other programs, attachments/03-modern-dialog.png) - the old tree dialog is light in Dark mode and shows a garbled title (2026-12-05) - binding
- Remove the clickable "path hints" hyperlink of the Change Directory dialog entirely - it is not needed and its text is cut (2026-12-05) - binding

### Session 2026-12-05

- Q: Which pickers are "the folder picker"? → A: Every folder picker of the program itself: the
  core's `GetTargetDirectory` (all its core callers and the plug-in service) and the plug-ins'
  shared helper `SplBrowseForFolderU8`. Separate programs with their own picker (the installer,
  the translator tool, the ZIP self-extractor stub) stay as they are. (autonomous run: item -
  its *Notes*)
- Q: The old dialog showed a comment line above the tree ("Select the directory you want to
  visit."); the modern picker has no such place. → A: The comment is not shown; the title says
  what is picked. The parameter stays (plug-in interface) and the strings stay (no translation
  churn). (autonomous run: item - its *Approach*) **Revised by review 2**: some callers' comment
  is the only explanation (Undelete: "... a temporary directory on a different logical disk than
  C:", asked again in a loop; UnCAB: which cabinet is wanted) - the comment is shown as a line of
  text in the picker (`IFileDialogCustomize::AddText`).
- Q: The old dialog was centred over the calling dialog; the modern picker places itself. → A:
  The picker is owned by the calling window and placed by Windows (as the standard Open
  dialog is); the "centre on" argument stays and is no longer used. (autonomous run:
  conservative - the standard dialog's own behaviour, no hooks into its window)
- Q: The picker follows the Windows app theme; the program's Dark theme is its own setting.
  When the program is Dark and Windows apps are light, should the picker be forced dark? → A:
  No: the modern picker is shown as Windows draws it (dark when Windows apps are dark). Forcing
  it needs the undocumented `SetPreferredAppMode`, which the program deliberately avoids
  (features 044 / 049). Recorded as a limit. (autonomous run: rule - the project's theme
  engine rule; the maintainer's decision names the standard picker as the answer)
- Q: Where does the picker open? → A: In the folder the caller gives; when that folder does not
  exist, in its nearest existing parent folder; when the text is not a local (`X:\...`) or
  network (`\\server\share...`) path (an archive path inside a file, a plug-in path such as
  `ftp://...`, a relative path, empty), in its nearest existing parent if it has one,
  otherwise Windows' own choice (the last folder it remembers). (autonomous run: item -
  *Expected*)
- Q: The network entry of the Change Drive menu started the old tree at *Network* and allowed
  nothing outside it. → A: The picker opens at *Network*; the user may navigate elsewhere (the
  modern picker has no root lock); whatever file-system folder is picked is used, as with any
  other folder. (autonomous run: conservative - the result is still a valid folder the panel
  can open; a lock is impossible in the modern picker)
- Q: When the modern picker cannot be created (a COM failure), should the old tree dialog be
  shown instead? → A: No fallback: nothing is picked (as Cancel), and the failure is traced.
  The program targets Windows 11+, where the picker always exists (constitution principle IV);
  keeping the old dialog as a second path would keep the garbled-title code alive. (autonomous
  run: rule - constitution IV, Windows commitment)
- Q: The plug-ins' helper also has a *network only* switch - does it start at *Network* too?
  → A: Yes, the same rule as the core (FR-008 covers both). (autonomous run: conservative -
  the same behaviour for the same switch)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Browse from Change Directory with the modern picker (Priority: P1)

A Czech user presses Shift+F7, opens the folder button's menu and chooses *Procházet*
(Browse, Ctrl+B). The modern Windows folder picker opens titled "Změnit adresář", showing the
folder that was in the path field. The user navigates (address bar, navigation pane, folder
list) or types a folder name, presses *Select Folder*; the path field holds the picked folder
whole (accented letters, CJK letters).

**Why this priority**: the route of the maintainer's report and the most used picker.

**Independent Test**: probe rows `cd-title-cs`, `cd-child`, `cd-missing`, `cd-cancel`.

**Acceptance Scenarios**:

1. **Given** the Czech UI and an accented folder in the field, **When** Browse opens, **Then**
   the picker's title equals the dialog's caption "Změnit adresář", the picker is the modern
   one, and *Select Folder* without typing puts that folder back into the field.
2. **Given** a folder in the field, **When** a child folder's name (20 CJK letters) is typed in
   the picker and selected, **Then** the field holds the child's full path.
3. **Given** a folder that does not exist under an existing one, **When** Browse opens, **Then**
   the picker shows the nearest existing parent.
4. **Given** the picker is open, **When** the user cancels, **Then** the field is unchanged and
   nothing is asked.

---

### User Story 2 - The Change Directory dialog without the hint link (Priority: P1)

The Change Directory dialog shows the path field, its folder button, *Send path directly to
plugin* and the buttons - no dotted hyperlink.

**Independent Test**: probe row `cd-hint`.

**Acceptance Scenarios**:

1. **Given** any language, **When** Shift+F7 opens the dialog, **Then** there is no control 457
   and no "path hints" / "nápověda k" text.

---

### User Story 3 - The same picker everywhere, with the same safety rules (Priority: P2)

Every other route (drive settings, Find, User Menu editor, Change Drive > network, archive
update, external command parameters, plug-ins) opens the same modern picker, and a picked
folder that does not fit is refused, never cut.

**Independent Test**: probe rows `drv-browse`, `cd-long`; builds of every plug-in that uses the
helper; saltests for the start-folder rule.

**Acceptance Scenarios**:

1. **Given** Configuration > Drives, **When** its browse button is pressed, **Then** the modern
   picker opens at the field's folder and *Select Folder* returns it.
2. **Given** a child folder whose UTF-8 path needs more than 259 bytes, **When** it is picked,
   **Then** "The path specified is too long." is shown and the field is unchanged.
3. **Given** a plug-in that calls the core service with code-page title / start folder, **When**
   a folder is picked, **Then** the plug-in receives the folder in its code-page form as before.

### Edge Cases

- A start folder given as an archive path (`C:\a.zip\dir`), a plug-in path (`ftp://host/`), a
  relative path or nothing: the picker opens at the nearest existing parent or at Windows'
  choice; never an error, never a non-folder item.
- A start folder longer than 259 units or with the `\\?\` prefix: the long form is tried, then
  its parents.
- A virtual place (This PC, a library, a phone) cannot be picked: the picker accepts only
  file-system folders.
- A picked network location (folder shortcut in NetHood) is followed to its target (core and
  plug-ins as before); a target that cannot be read whole is refused (286 / 304).
- The picker cannot be created (COM failure): nothing is picked (FALSE), as when the user
  cancels; no fallback to the old tree dialog.
- A picked folder whose path does not fit the caller's buffer: refused with the too-long
  message (core: `IDS_TOOLONGPATH`; plug-ins: their existing message).

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Every *Browse* for a folder of the core (`GetTargetDirectory`) and of the
  plug-ins' helper (`SplBrowseForFolderU8`) MUST show the modern Windows folder picker that
  accepts only file-system folders.
- **FR-002**: The picker's title MUST be the caller's title shown correctly for any language
  (the core's callers pass UTF-8; the plug-in service converts the plug-ins' code-page text).
- **FR-003**: The picker MUST open in the caller's start folder, or its nearest existing parent,
  or (no usable folder) wherever Windows chooses; the decision which candidate folders to try
  MUST be a pure rule checked by `saltests`.
- **FR-004**: The picked folder MUST be returned exactly as before: UTF-8 for the core, the
  code-page form for plug-ins through the core service, UTF-8 for the helper; a NetHood folder
  shortcut resolved to its target; a path that does not fit the caller's buffer refused with the
  existing message and the caller's buffer unchanged; never cut.
- **FR-005**: Cancel (or a picker that cannot be shown) MUST return "nothing picked" and change
  nothing.
- **FR-006**: The Change Directory dialog MUST NOT contain the hint hyperlink; its control and
  string MUST be removed and every enabled language's translation refreshed.
- **FR-007**: The plug-in interface MUST NOT change (same functions, same parameters, same
  encodings); the centre window, which the modern picker cannot use, is accepted and ignored;
  the comment is shown as a line of text in the picker (review 2).
- **FR-008**: A *network only* request (the Change Drive menu's network entry; the plug-ins'
  helper with its network switch) MUST open the picker at *Network*.

### Key Entities

- **Start folder candidates**: the list of folders the picker tries to open in, derived from the
  caller's start text: the text itself when it is an absolute local or UNC path, then each of
  its parents up to the root.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Probe `mfp453_probe`: all 7 rows PASS on the build of this feature (before: 7 FAIL
  at `c9571a26`).
- **SC-002**: In the Czech UI the picker's title is exactly the calling dialog's caption.
- **SC-003**: `saltests` with the new start-folder checks: 0 failed; a negative control (the
  rule broken on purpose) fails.
- **SC-004**: `build.cmd full` succeeds with the refreshed translations (the removed string and
  control gone from every enabled language).

## Assumptions

- Assumption (autonomous run): the modern picker follows the Windows app theme; the program's
  own Dark theme cannot make it dark when Windows apps are light without the undocumented API
  the project avoids. On a Windows with dark apps it is dark.
- Assumption (autonomous run): the old comment strings (`IDS_*TEXT` of the browse calls) stay in
  the language files - since review 2 they are shown again, as a line of text in the picker.
- Assumption (autonomous run): the separate programs (installer `src/setup/`, translator
  `src/translator/`, ZIP self-extractor) are out of scope (the item's *Notes*).
- Real-mouse checks (picking by clicking in the navigation pane, the Dark look with Windows in
  dark app mode) are owed to a person (release checklist).
