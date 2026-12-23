# Fix log - 542

Backlog item `drag-and-drop-and-the-shell-context-menu-act-on-twin-when`. HEAD at the start: 89de79c0c, Windows 11 26300.

## Measured before any change

`probe/measure_shell_names.cpp` (a small program calling the shell the way the core does):

| What | Result |
|---|---|
| shell parses `twin.` / `gap ` / `dir.\in.txt` | `twin` / `gap` / `dir\in.txt` - the other item |
| shell parses the exact forms (`\\?\...`) | 0x80070057 |
| plain CF_HDROP, copy of `twin.` | `twin` was copied |
| plain CF_HDROP, move of `gap ` | `gap` was moved |
| own CF_HDROP with exact forms, Explorer's drop | nothing taken, nothing lost; also for an ordinary name in the exact form |
| Recycle Bin: folder with `twin.` + `twin`, `CON`, `d.\x` + `d\x` | recycled whole |
| Recycle Bin: folder with a lone `dot.` | 0x80070002, nothing touched, stays |

`probe/fs542_in.ps1` in Windows Sandbox: FAT32, exFAT and NTFS keep `dot.` / `dot`, `gap ` / `gap` apart in create, read,
move and delete with exact paths. SMB: not measured (error 1231, the sandbox has no network).

Reachability by code: `CreateIContextMenu2Aux` (`src/shellib.cpp`) has no name check; the panel's drag builds its object
with `namesMustBeValid` and ends without a word when refused; `CFindDialog::InvokeContextMenu` / `OnDrag` hand names
over unchecked or silently; `DeleteThroughRecycleBin` and `CFindDialog::OnDelete` call `CShellDelete::Run(SHDEL_PERMANENT)`
after the Yes; `DoCopyFile`, `DoMoveFile`, `DoDeleteFile` refuse by `FileNameIsInvalid` (error 123).

## Analyze

One HIGH finding (FR-001 against the assumption on the User Menu): FR-001 narrowed; second pass: none. FR-014 has no code task by nature; T019 and T022 check it.

## Design changes on the way

- **The items the user agreed to delete** go to a script builder of its own (`src/saldelscript.h/.cpp`), not to
  `CFilesWindow::BuildScriptMain`: that one takes the panel's selection in one folder, the Find window has full paths from
  any folders. It walks with a loop, deletes a link as the link, skips an item that lies in another selected folder - but not
  when a link lies between them (then the item is deleted by itself, before the link).
- **A folder that is only *listed* under another name** (a server that strips the ending would list `d` for `d.`) is refused
  whole by the builder (`FileIsUnderItsOwnName`), the item is reported.
- **The folders with an altered name inside** run first, each in a shell operation of its own with `FOF_NOERRORUI`. Only
  "not found", "path not found", "invalid name" and "invalid parameter" set such a folder aside; any other failure (a file in
  use) gives it back to the ordinary run with the shell's Retry. The walk that looks for such names has a limit (200,000
  entries, 5 s in one run); past it a folder is left to the shell as before.
- **Shift+Delete in the Find window** stays the shell's, with its question, unless an item cannot be given to it; then the
  program asks and its worker deletes all of the selection.
- **Change Case of a file `dot.`** stays refused as before (FR-013: the new name is a new name).
- **Progress in the Find window**: the progress dialog is modal to that window, in its thread; Minimize is off there (the
  disabled parent would stay behind).

- **A selected item with an altered name in the Find window** (`dot.` listed beside the folder that holds it, a file `CON`)
  is set aside and offered like the others when it is deleted to the Recycle Bin; before it was only reported as not deleted.
  The panel keeps its own message for a selected `dot.` (518), which names Shift+Delete.
- **A server that strips the ending**: a target `dot.` that comes out of its creation as `dot` is removed again and refused.

## Findings fixed on the way

- `OpenFolderAndFocusItem`, the panel folder's context menu and a paste into a folder named with a trailing dot did nothing
  without a word; they now say the same message (SC-004).

## Translations

Two texts of `salamand` changed: 14154 `IDS_SHDEL_SETASIDE` (names the shell cannot handle are a reason too) and the new
14173 `IDS_SHELLNAME_REFUSED`; `git diff` of the eight `salamand.slt` shows only these two lines each.

- Export: `python -m translate.export` for `salamand` (1/1); 14154 was set to `english_fallback` in the eight `.origin` files
  so that the merge renews it (keys `STRINGTABLE:154:14154`, `STRINGTABLE:155:14173`).
- Merge: `python -m translate.merge --module salamand --templates <templates> --formality prefer_more --budget ...`. The
  first run had `--budget 2000` and stopped after czech, german and french (1,773 characters); the second finished the other
  five (2,955 characters). 0 validation failures. `python -m translate.slt --verify`: byte-exact for every file.
- Pins: both texts in all eight languages, in `translations/ui-overrides.json` (note `_feature_542`): DeepL is informal in
  de / fr / nl / es, and the command names in 14173 have to be those of the program's menus in each language.

## Measured after

`probe/exact542_sbx.ps1` runs `exact542_in.ps1` in Windows Sandbox (Windows 11, build of the host) for the Release build before
the change (`before`, of 89de79c0c) and after it (`after`), the last run of `after` with page heap:

| Rows | before | after |
|---|---|---|
| A: open, edit, Properties, menu of `twin.` and of an item in `dir.` | the shell got `twin` (properties of `twin`, its menu, "Open with") | 5 PASS: the message, nothing starts |
| A: Find window Copy / Properties | clipboard `...\twin` twice; the shell's sheet of two `twin` | PASS: `\\?\...\twin.` and `...\twin`; the message |
| A: controls (properties, menu, mouse drag of ordinary files) | PASS | PASS |
| A: `twin.` dragged with the mouse to the other panel (Ctrl) | nothing happens | PASS: `twin.` with its own text |
| A: E-mail of `twin.`; Enter on `dir.\go.lnk` beside `dir\go.lnk` | offered for sending; the panel goes to the target of `dir\go.lnk` | PASS: the message; the right folder |
| B: `dot.` in a folder, mixed selection, links, a file in use, a hidden folder | FAIL: the shell's "Item not found", the folder stays | PASS |
| B: `twin.` beside `twin`, three levels of 250-unit names, ordinary items | PASS | PASS (recycled as before / asked and deleted) |
| B: a file `CON` | reported, not deleted | PASS: asked, deleted |
| B: Find window: folder, nested items, `a.b.` with Delete and Shift+Delete | FAIL | PASS, `a.b` stays |
| C: copy (NTFS with a stream, FAT32), beside / over an existing name, move, move to another volume, permanent delete | FAIL: error 123 | PASS |
| C: a typed new name `new.` | `new` | `new` (as before) |

Regression suite (`tools/regression`, state cp1250-lpe1, groups browse, copy, move, delete): PASS 28, FAIL 0, KNOWN 0; `copy_unicode`,
`delete_perm_unicode`, `delete_unicode` and `delete_long` were known failures before this feature.

`saltests`: 777,193 checks, 0 failed. Encoding guard strict: 0. `build.cmd full` and `build.cmd full release`: BUILD SUCCEEDED.
Mistakes of the probe found on the way: a function named `Del` (the alias of `Remove-Item` wins), a click on the focused item
starts the rename in the panel, the mask `twin.` lists `twin` too, a property sheet of the shell left open disturbed the next rows.

## Review

### Second opinion of `codex` (read only, 12 findings; `agy` was at its quota)

Fixed: a target name the server changes while creating it (2); a link named `junction.` checked like a folder (5); a folder
replaced by a link while the hidden-folder question stood open (1); an operation the shell stopped without a reason ends the
run (8); names that could not be collected (low memory) are refused, not let through (10); device names set aside (11); a Find
window closed by the program's exit while its delete runs closes after it (7). Older code used by the new one: `D` and `d` of a
case-sensitive folder are not joined in the Find window's common path (4), its static name buffer is gone - each Find window
has a thread of its own (6).
Not taken: a hidden *link* is deleted without the hidden-folder question (9) - so does the panel's delete (062, 197), only the
link goes; the ending of a *parent* folder is not checked again for each file (3) - the panel lists through the same path, no
operation of the program checks it; found items inside a deleted folder stay listed (12) - as before.

### Review 1 (independent agent): one MUST

- **MUST** (5): Files > E-mail gave the plain path of `twin.` to the mail program - fixed: the message names the file and nothing is
  sent, also for a file found inside a selected folder (`EmailAddFile`, row A-MAIL).
- Found when the routes were enumerated again after it: a shortcut `dir.\go.lnk` was read from `dir\go.lnk` - fixed in
  `SalShellLinkLoadNameAlloc` (its three callers; `saltests`, row A-LNK).
- SHOULD (3), a path longer than the shell parses (over 32,000 units) is reported, not offered: kept, it is FR-002 of feature 518
  and the program's own delete ends at the same length.
- SHOULD, missing evidence: the regression suite and the drag rows ran after the review began, see *Measured after*.
- NOTE (2), the exit is refused without a message while the Find window deletes; NOTE (2), an item inside a kept folder is not
  named in the report: kept, nothing is lost. NOTE (1), the spec's clarification on selected items: completed.
- Older defect (6): `src/mapi.cpp` overruns the heap when it builds the subject - Inbox `email-files-subject-heap-overrun`.
- Its open question about `SetCompressAndEncryptedAttrs` after a refused target: the function does nothing without a handle.
