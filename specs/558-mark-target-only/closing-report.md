# Closing report - 558-mark-target-only

Backlog item: mark-only-files-in-the-target-folder - Mark only files unpacked into the target folder; Cancel on a server hangs the window
Outcome: closed

## What changed

- Only files an external unpacker (or a script it runs) puts into the target folder or below it get the archive's Mark of the Web. The program does not look beside the archive, in folders the command
  names, where files are moved to, or behind links. `src/common/salcmdpaths.h` and the parts of `salzonewatch.h` / `salzonerun.h` that served those places are gone (seven files: 4,130 -> 2,870 lines), and with them
  the search for links that the item `added-unpacker-waits-while-the-target-is-searched-for-links` is about: at its next run or triage it will be found not reproduced.
- `src/arcmark.*`, `salzonework.h`, `salzonerun.h`: preparing, watching, marking and the removal of the temporary folder are on a thread of the unpack; the main thread makes no call that can wait for a server,
  the one that cancels a waiting call included.
- `src/fileswn7.cpp`, `arcmark.*`: a new target folder the program made itself goes after *Cancel* also on a server, on a thread, and only the empty folders that were there at *Cancel*.
- `src/worker.cpp`, `src/fileswn6.cpp`: a folder the network still holds for a moment is moved without a question.
- `PRIVACY.md`, `CHANGELOG.md`, one text of the wait window in 11 languages.

## Measurements (before / after, commands)

`fix-log.md`, *Before* and *After*: the longest time the window did not answer after *Cancel* on a network folder with 8,000 files 3.8 / 10.5 / 11.9 s -> 0.25 s; the worst of 63 rows 265 ms.

## Checks (encoding guard, build, saltests, probes - with numbers)

Encoding guard TOTAL: 0, all other guards 0 findings; `build.cmd full` Debug and Release, `translator.vcxproj` from scratch succeeded; `saltests` 791,687 checks, 0 failed; `mark558_probe.ps1` 63 rows and
`mark557_probe.ps1` 34 rows without a FAIL; Windows Sandbox (ReFS, exFAT, mounted volume, policy; Release build) without a FAIL, FIXEDNET not driven there; the older probes: table in `fix-log.md`.
The user's command compared with 0.7.0 in 140 cases: no difference but the marks and the random name of the temporary folder.

`speckit-analyze` was done by reading the artifacts against each other, not by the skill.

## Reviews (findings and what was done)

Three independent ones: 1 MUST (repaired), then 0 MUST, then 0 MUST on the final code. Tables in `fix-log.md`, *Review*.

## Owed to a person (the lines added to the release checklist)

Nothing.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

"Moving directory ... Access is denied" while unpacking to a server (also in 0.7.0); the emptied temporary folder that stayed when another program had held a file in it.

## New Inbox items (slug - title)

`unpack-repeated-after-cancel-leaves-or-deletes-an-empty` - The same unpack repeated after Cancel can leave or delete an empty folder (severity 3).
