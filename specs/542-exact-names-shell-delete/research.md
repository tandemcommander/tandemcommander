# Research - 542

## R1 What the shell and drop targets do with an exact path
**Decision**: own `CF_HDROP` with the `\\?\` form only for the altered items; shell menu / Properties / open refused.
**Evidence**: `probe/measure_shell_names.cpp`: the shell parses `twin.` as `twin`, and refuses the exact form (0x80070057).
Explorer's drop takes nothing from an exact form, not even for an ordinary name - ordinary items keep the plain form.
**Alternatives**: a short (8.3) name - most data drives have none; refusing the drag - the program's own panels can take it.

## R2 Where the refusal is
**Decision**: a message at each user action, and a silent refusal inside `CreateItemIdList` and `GetShellFolder` (every
component), so that a route forgotten here fails instead of acting on another item.

## R3 Who deletes after the Yes
**Decision**: a standalone builder of the worker's script from full paths.
**Rationale**: `BuildScriptDir` belongs to a panel (its listing, its path), the Find window has none; the shell just
refused these items. The builder walks with a loop, never follows a link, asks about hidden / system folders by the
user's setting.
**Alternatives**: a panel-bound script - not usable in Find; calling the worker's delete functions directly - no progress, no Cancel.

## R4 Folder with a name the shell cannot handle
**Decision**: look for altered names first (limited), recycle such a folder in an operation of its own without the
shell's error box; refused with "not found" / "invalid name" and still there -> set aside.
**Rationale**: only a lone altered name is refused; `twin.` beside `twin`, `CON`, `d.\x` beside `d\x` are recycled whole.
Any other error is tried again the ordinary way, so a file in use shows the shell's Retry as today.
**Alternatives**: always set aside - deletes permanently what can be recycled; no shell error box for all items - loses Retry / administrator rights.

## R5 Altered names in the worker
**Decision**: the check for "invalid name" stays for new names; a source name, and a target name kept from the source,
are used as they are. Every file function already uses the `\\?\` form.
**Evidence**: FAT32, exFAT and NTFS keep `dot.` / `dot` and `gap ` / `gap` apart in every operation (`probe/fs542_in.ps1`).
A server that trims names cannot be excluded (not measured: no network in the sandbox) -> before a file with an altered
name is used, the drive must return exactly that name, else error 123 as today.

## R6 Find window and the progress dialog
**Decision**: modal `CProgressDialog` in the Find window's own thread, so that the list is cleaned after the delete.
`StartProgressDialog` may be called by the main thread only. While it runs `CFindDialog::CanClose` is FALSE - the
program's exit is refused as during its other operations.
