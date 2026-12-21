# Closing report - 516-drop-long-names
Backlog item: drop-onto-user-menu-bar-command-line-or-viewer-long-names - Drop and paste of files: long names unsafe, code-page fallbacks
Outcome: closed

## What changed

- One bounded reader for a dropped file list (`SalDropFilesFirstPathU8` / `SalGetDropFirstPathU8`,
  `src/common/salclip.*`, `src/shellib.*`): the first path whole, wide names as WTF-8 below 32,767
  UTF-16 units, narrow names decoded strictly from the ANSI code page (invalid bytes refused, never
  guessed), the list checked to end inside its memory block.
- User menu bar (`src/toolbar5.cpp`): no fixed buffers (the 400-byte stack overwrite is gone), no
  code-page fallback; the button is created with the whole path; only a path beyond Windows' limit is
  refused with "The path specified is too long." (posted, shown after the drop).
- The user menu itself keeps such a button (reviews 1-2): item names and commands of fewer than
  32,767 UTF-16 units are loaded from the registry, checked on the configuration page, run
  (`ExpandCommand2`, the command line on the heap, `CheckIfCanBeExecuted` in units), given an icon,
  shown in the tooltip and button text, and imported from another configuration.
- Command line (`src/editwnd.cpp`): the whole path is inserted when it fits the line's limit, else
  refused with the message; archive paths counted in units; plug-in file-system paths keep their
  contract; text drops bounded.
- Viewer (`src/viewer3.cpp`): `DragQueryFileW` length first, heap buffer, no ANSI fallback.
- Directory line (`src/stswnd.cpp`): heap buffers, the shared reader, dropped text as UTF-8.
- Paste / drop into a folder (`src/shellib.cpp`): the data and name-map blocks are validated before
  parsing; a copy record whose name cannot be decoded strictly refuses the whole operation.
- Low memory never costs the user's menu (reviews 3-4): a user menu not loaded whole is not saved
  over the stored one, `LoadUMI` replaces items only when every copy exists, the configuration page
  never copies back a menu it could not copy, the import parser fails closed.

## Measurements (before / after, commands)

- Before (HEAD eb5178e6a, `probe/measure.cpp`, the branches copied verbatim, `cl /GS- /Od`): a
  400-byte narrow name OVERWROTE the stack canary; 87 CJK letters became `C:\T\????...`; the command
  line refused a 300-unit path; the viewer's `DragQueryFileW` cut 300 units to 259.
- After (`probe/measure_after.cpp` against `salclip.cpp`): all rows PASS, failed 0; negative control
  (two mutations of the reader) failed 2.
- User menu rule (`probe/um_check.cpp`, `probe/um_check_build.cmd`): 4 PASS (87 CJK drop, 32,766 /
  32,767 units, 10,922 CJK); mutated to `strlen < MAX_PATH`: 3 FAIL.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- `.\build.cmd` -> `BUILD SUCCEEDED` (Debug x64).
- `saltests` -> `661968 checks, 0 failed` (new: `TestDropFirstPath516`, user menu rule rows, import
  `maxNameCmd` rows).
- No UI string, dialog or resource changed: no `.slt` refresh, no `build.cmd full` needed.
- GUI: drag and drop and the clipboard cannot be driven on the hidden desktop - NOT DRIVEN, owed to a
  person (below).

## Reviews (findings and what was done)

- Review 1: MUST M1 - the bar created buttons the user menu could not hold (`strcpy` overflow on the
  configuration page, not runnable, gone after a restart); first fixed by refusing beyond 259 bytes;
  N1, N3 fixed; N2, N5 accepted.
- Second opinion (codex, read-only): unbounded text / fake-real-path / paste-block reads, leaks, the
  plug-in FS block size, unchecked `IsGood` - fixed.
- Review 2: MUST M2 - the 259-byte refusal broke the binding decision "lengths follow Windows";
  fixed by lifting the user menu's own name / command limits; S1 gone; N-a fixed; N-b..N-d accepted.
- Review 3: no MUST; S1 (Icon button), S2 (startup low memory could erase the stored menu), S3
  (import check cut a path), N1 fixed; with a second opinion: `LoadUMI`, the import parser's low
  memory, the batch `call ` prefix, Browse on the command field - fixed.
- Review 4: no MUST; S1 (the configuration page's failed copy could be copied back), N1, N2 fixed;
  N3, N4 accepted.
- Details: `fix-log.md`, section *Review*.

## Owed to a person (the lines added to the release checklist)

2 checks added to `manual-checks-owed-before-the-next-release`:
- drag `C:\T\` + 87 Chinese letters and a 300-character path onto the user menu bar (button runs,
  tooltip, configuration page, Icon button, survives a restart), the command line, the viewer and -
  a folder - the directory line; a path over the command line's limit shows the message;
- paste and drag such files into a panel folder: exact names, nothing guessed.

CHANGELOG entry (the tree has no `## [Unreleased]` section - the newest is the published 0.6.1; the
maintainer adds it at the next release):

```
- **Dropping files with long or non-Latin names could crash the program or pick another file**
  (feature 516): a file dragged onto the user menu bar with a long name could overwrite memory, a
  name with letters outside the system code page became question marks, the command line refused or
  shortened long paths and the viewer opened a shortened name. Now the user menu bar, the command
  line, the viewer and the directory line take the whole path - up to Windows' own limit - and the
  user menu keeps, runs and reloads such a button; a path that does not fit the command line is
  refused with a message instead of being cut, and pasted files whose names cannot be read exactly
  are refused instead of guessed. An older version removes a user menu item whose name or command is
  longer than 259 bytes when it saves its settings.
```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- F1-F4 (measurement): the bar's name part and `$` doubling unbounded; the directory line's
  code-page fallback and its UTF-8 text route; the drop onto an existing long-named button.
- `CUserMenuItem::Set` freed nothing on a partial failure; a dropped item was added without
  `IsGood()`; the tooltip `lstrcpy` into `TOOLTIP_TEXT_MAX`; the 80-byte button text cut inside a
  letter; the narrow pre-check under the UTF-8 code page; the import report labels cut inside a
  letter; the batch `call ` prefix not counted; `LoadUMI` and the import parser on low memory.

## New Inbox items (slug - title)

None. The byte limits left in the user menu (arguments, initial directory, icon, a typed name in the
configuration list, the icon dialog's file field) were logged on the existing umbrella item
`259-byte-limits-kept`.
