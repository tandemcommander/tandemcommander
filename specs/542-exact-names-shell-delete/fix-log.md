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

## Review
