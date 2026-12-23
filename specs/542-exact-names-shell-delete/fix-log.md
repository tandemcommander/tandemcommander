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
| A: `twin.` and `dir.` moved to an SFTP server | the text of `twin` arrives, **`twin` and `dir\x.txt` are deleted** | PASS: their own text, `twin` and `dir` stay |
| A: `twin.`, or a file in `dir.`, packed with move by an external archiver | the archiver reads `twin`, `dir\x.txt` | PASS: the message, it is not started |
| A: Command Shell and a typed command in the panel of `dir.` | run in `dir` | PASS: the message |
| A: `twin.` moved into a ZIP archive | `twin.` with its own text | the same |
| B: a folder replaced by a junction during the question about another one | (build of review 1) the file the junction leads to is deleted | PASS: it stays, `D` is reported |
| B: the chosen folder itself replaced by a junction during a question answered No | (build of review 2) the file the junction leads to is deleted | PASS: it stays, `D` is reported |
| B: the same while "cancel this operation?" (Esc) is open | (build of review 2) not driven: Esc came too late; the reviewer's harness showed the file in the script | PASS |
| B: `dot.` in a folder, mixed selection, links, a file in use, a hidden folder | FAIL: the shell's "Item not found", the folder stays | PASS |
| B: `twin.` beside `twin`, three levels of 250-unit names, ordinary items | PASS | PASS (recycled as before / asked and deleted) |
| B: a file `CON` | reported, not deleted | PASS: asked, deleted |
| B: Find window: folder, nested items, `a.b.` with Delete and Shift+Delete | FAIL | PASS, `a.b` stays |
| C: copy (NTFS with a stream, FAT32), beside / over an existing name, move, move to another volume, permanent delete | FAIL: error 123 | PASS |
| C: a typed new name `new.` | `new` | `new` (as before) |

Regression suite (`tools/regression`, state cp1250-lpe1, groups browse, copy, move, delete): PASS 28, FAIL 0, KNOWN 0; `copy_unicode`,
`delete_perm_unicode`, `delete_unicode` and `delete_long` were known failures before this feature.

After review 2: every row of the probe again with page heap: 0 FAIL; regression groups copy, move, delete, pack, unpack: PASS 19, FAIL 0,
KNOWN 0. After review 3 (only `src/saldelscript.cpp` changed): the rows B-RACE*, B-HIDDEN and the three Shift rows, all PASS.

After review 4 (again only `src/saldelscript.cpp`), with page heap, against the build of review 3 (`rev4` = 723542b84): B-RACEPAST PASS
(before the fix the file the junction leads to is deleted), B-FINDTWICE PASS (before: "Error Deleting File" for every file), every other
B row PASS. The rows that need a key held (B-RACEESC, B-FINDNEST, B-FINDSHIFT, B-FINDSHCTL) did not see the key at the end of a long run:
they were run alone and pass; that is the probe, not the program.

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

### Review 2 (independent agent): two MUST

- **MUST** (7): an upload to an SFTP server read `twin` for `twin.`, and a move then deleted `twin` - `CLocalWidePath` of the SFTP
  plug-in used the plain path. Fixed there (`SalExactPathU8Alloc`), for uploads and downloads. (A search of the other plug-ins was
  written here as "none": wrong, it looked for file calls only, see review 3.) **External archivers** got `twin.` in their list file, or `dir.` as their folder; RAR's move
  would delete the other file. Fixed: refused with the message before the archiver starts (`PackExternalPathIsExact`: the archive's
  name, the source and working folder, every name of the list).
- **MUST** (5): a folder replaced by a link while a question about *another* folder stood open was walked. Fixed: every
  folder is looked at again just before it is listed, and after a question the folders above it too.
- SHOULD (4): Command Shell in the panel of `dir.` started in `dir` - refused with the message; the same for a command typed in the command line.
  The User Menu stays outside, as the spec says: its text is the user's, who may add `\\?\` in it. A refusal there was tried and taken back.
- SHOULD (3), probe rows: A-SHELL, A-CMDLINE, A-ARC, A-ARCDIR, A-ZIP, A-SFTP, A-SFTPDIR, B-RACE, each with a control; the Shift rows
  check that Shift is down.
- NOTE (3), older, also with ordinary names: a nested selection in the Find window still shows the shell's "Access to the Recycle Bin was denied" - Inbox.
- NOTE (2), a move on the same volume does not check the name it ends with: kept, Windows refuses to rename over an existing file, so
  nothing is overwritten. NOTE (2), selected folders are matched byte by byte: kept, the paths of one selection come from one listing.

### Review 3 (independent agent): three MUST, one inside the scope

- **MUST** (5): the check of review 2 ran only after the answer Yes. With No, or after Esc and No to "cancel this operation?", a folder
  above that had been replaced by a link was walked on, and a file the link leads to was deleted. Fixed: after any question, whatever the
  answer, all open folders are looked at again before the walk goes on (`OpenFolderReplaced`; rows B-RACENO, B-RACEESC).
- **MUST** (7), older, outside the item: Delete and "Copy To" in the PictView window, and the Git Client's Discard of an untracked file, hand
  the plain path to the shell. Checked in the code: true. Not in the scope of this item (a panel's drag, menu and deletes), severity 6 or more:
  Inbox `pictview-delete-and-copy-to-act-on-another-file`, `git-client-discard-of-an-untracked-file-whose-name-ends-with`
  (stop-rules rule 11); FR-001 says so now.
- SHOULD (3): the Inbox item of review 2's Find window note was not written yet - `find-window-deleting-a-folder-with-items-inside-it-shows-an`.
- NOTE (3): a folder walked to its end and replaced by a link before the worker deletes is deleted through the link - kept: the panel's own
  delete has the same gap, and closing it needs a check in the worker at the moment of each delete.
- NOTE (2): an SFTP upload does not check that a network drive returned the asked name; NOTE (1): the SFTP rows cover uploads, not
  downloads into `dir.` - recorded as limits.

### Review 4 (independent agent): no MUST

- SHOULD (4): a selected folder walked to its end and then replaced by a junction during a question about a *later* folder was deleted
  through the junction. Fixed: when the walk of all items is over, every folder the operations lead through is looked at once more
  (`LeadsThroughLinkNow`, only after a question); such an item is reported and stays (row B-RACEPAST). What is left is the time while the
  worker itself deletes and asks: older, the same in the panel's own delete with the Recycle Bin off (measured by the reviewer on the build before). Not fixed here although 4: the
  worker does not know which item was selected, and a plain "is a folder above it a link" would refuse deletes in a panel that stands in a
  junction or in an expanded junction of the Tree view. Inbox `permanent-delete-through-a-folder-replaced-by-a-link`; FR-009 says so now.
- SHOULD (3): an item the Find window lists twice (the same folder searched twice) was put in the script twice, a false error for every
  file. Fixed: a path is taken once (row B-FINDTWICE). Compared byte by byte: `D` and `d` may be two folders.
- NOTE (2): without a key held, a drag of `twin.` copies where an ordinary file is moved (the shell's drop target decides): kept, Shift moves.
- NOTE (2): the report "were not deleted" stands before the worker starts: kept, the progress dialog would come over it; the Inbox item covers the time.
- NOTE (1): a folder with a file in use and `dot.`, freed before Retry, may still show the shell's "Item not found": kept, read only.
- NOTE (1): `CopyFilesTo` gives plain paths to the shell, but no way leads there with such a name.

### Review 5 (independent agent): no MUST, no SHOULD

21 rows of the probe run again on HEAD (all PASS) and on the build before (17 FAIL as the item says, one of them a Shift the probe did
not deliver), and five rows of its own against the build of review 3: several replaced folders, one of them nested; a folder partly kept; links selected; every item listed twice.

- NOTE (2): the last look at all folders cannot be cancelled (2.7 s for 30,000 folders on a local disk) and may run without a question
  when a clock tick falls into the check for Esc: kept, it errs on the safe side.
- NOTE (1): the question about the items set aside may name an item listed twice in the Find window twice: kept, it is deleted once.
- NOTE (1): CHANGELOG and FEATURE-HISTORY had no entry yet: written at the closing.
- Not measured by anyone: a network server that strips the ending of a name; that check is verified by reading.
