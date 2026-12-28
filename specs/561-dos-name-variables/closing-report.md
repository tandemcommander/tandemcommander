# Closing report - 561-dos-name-variables

Backlog item: short-dos-name-variables-are-removed-from-commands-of - Short DOS name variables are removed from commands of external programs
Outcome: closed

## What changed

- **External archivers**: `$(ArchiveDOSFullName)`, `$(ArchiveDOSFileName)`, `$(ListDOSFullName)` and `$(TargetDOSPath)` are gone. A stored command that uses one is converted when the settings
  are loaded (also imported ones) to the variable with the long name in quotation marks, and stored at once (`src/common/salarcdosvar.h`, `src/packers.cpp`). The marks are placed as the
  started program reads them; a text behind `cmd /c` gets the pair of marks `cmd.exe` takes away.
- **User menu, viewers, editors, Make File List**, and the editor of Batch Rename and Registry Editor: the DOS variables are no longer offered; stored commands stay as they are and work.
- 26 texts removed in all 11 languages; three help pages; `CHANGELOG.md` (two entries). `README.md` and `PRIVACY.md` checked: nothing to change.
- Short names the program takes itself for very long paths are untouched.

Both maintainer decisions are followed.

## Measurements (before / after, commands)

`fix-log.md`, *Before* and *After*. `probe/dos561_probe.ps1`: PASS 15, FAIL 15 -> PASS 44, FAIL 0. On a disk without short names `tar.exe` ended with an error -> the files are unpacked.
`probe/cmd561_compare.cpp` (old and new command run by the real `cmd.exe`): 0 of 5,794 commands that worked before differ.

## Checks (encoding guard, build, saltests, probes - with numbers)

Encoding guard TOTAL: 0; `build.cmd full` succeeded, every guard 0; `translator.vcxproj` from scratch built; `saltests` 794,496 checks, 0 failed; probe of feature 554, rows with converted commands: PASS 26, FAIL 0.
Every probe restored the registry identically.

## Reviews (findings and what was done)

Six independent refute-first reviews. The first five had seven MUST findings in all, each a form of a command that broke by its quotation marks (severity 4 to 6); six are repaired with tests,
one (`hh.exe`, which takes no marks at all) follows from the first decision and is named in the changelog. The sixth has no MUST; its two SHOULD are done. Tables in `fix-log.md`, *Review*.

## Owed to a person (the lines added to the release checklist)

None.

## For the maintainer to know

- Commands read by an interpreter with rules of its own (`powershell -Command`, `bash -c`, a second `cmd /c "..."`, `for /f`, `hh.exe -decompile`) are converted by the same rule and may need a
  look; the changelog says so.
- The option *Support long names* of an **unpacker** has no effect any more (it decided only about the limit of 128 characters). The check box stays; removing it would be a change of its own.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

Packing with *Support long names* off was refused in nearly every folder (since feature 069, severity 4); DOS variables in the menus of Batch Rename and Registry Editor (2); a help page about the
removed limit (2); the feature's probe removed a folder it had not made (3).

## New Inbox items (slug - title)

None. Nothing was left behind: the folders of the run and of the reviewers below `%TEMP%` were removed, nothing was written into the root of a drive.
