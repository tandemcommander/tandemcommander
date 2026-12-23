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

## Design changes on the way

## Findings fixed on the way

## Measured after

## Review
