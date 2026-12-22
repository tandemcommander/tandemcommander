# Closing report - 526-lossy-code-page-fallbacks

Backlog item: lossy-code-page-fallbacks-for-icons-shares-and-streams - Remaining code-page conversions: fix the lossy ones, sort the rest
Outcome: closed

## What changed

- The question "alternate streams will be lost" shows every stream name as it is. When the names cannot be read, or the
  question cannot be opened, the operation no longer goes on as if the user had agreed.
- A typed command runs also when COMSPEC names a shell in a folder with any letters; no COMSPEC, or one that is too long, is said
  aloud. The "do not run" policy is asked with the shell's bare name (a quoted one got through).
- The list file of a custom external archiver holds the exact name in the console or the Windows code page, or packing is
  refused with the name and the reason. Before, the archiver got another name.
- Shares, server links, icon locations, shell names, junctions, shortcuts and dragged paths stay in UTF-8 / UTF-16 to the end.
- Every remaining line with the code page (225) is sorted in `code-page-lines.tsv`; `check_lines.py` compares it with the source.
- `recommendation.md`: do **not** set `activeCodePage=UTF-8` now, and why. Nothing was switched on.

### CHANGELOG entry (no `[Unreleased]` section exists - for the maintainer to add)

- **Names with letters outside the system code page were garbled in the last few places** (feature 526): the question about
  alternate streams showed `??` for their names and left some out; a command typed in the command line failed when the
  COMSPEC shell is in a folder with such letters; a custom external packer got a wrong name in its file list. The names are whole
  now, and a name an old packer cannot be given is refused with a message. A shell forbidden by the "Don't run specified Windows
  applications" policy could still be started from the command line when its path has a space; it no longer can. Limit: a packer
  with *Need list of files in ANSI charset* checked now really gets that code page - one that in fact reads UTF-8 (7-Zip without
  `-scsWIN`) needs `$(ListUnicodeFullName)` or its own switch.

## Measurements (before / after, commands)

`probe/cp526_sbx.ps1` in Windows Sandbox, Release builds:

| Row | Before (55acc26d1) | After (c81ee2f94) |
|---|---|---|
| STREAM | FAIL | PASS |
| STREAM-MANY | FAIL | PASS |
| STREAM-ZONE | PASS | PASS |
| SHARE | PASS | PASS |
| PACK-DIR | PASS; FAIL at 989db5f73 | PASS |
| PACK-NAME | FAIL | PASS |
| PACK-EMPTY | not run (FAIL at a1dfa5e55) | PASS |
| PACK-ANSI | FAIL | PASS |
| COMSPEC | FAIL | PASS |
| LIMIT | PASS | PASS |
| COMSPEC-A | PASS | PASS |
| COMSPEC-NONE | FAIL | PASS |
| COMSPEC-LONG | PASS | PASS |
| POLICY | FAIL | PASS |

## Checks

- `check_encoding.py --strict` TOTAL 0; `check_cp_calls.py` OK; `check_path_buffers.py` 0 findings; `check_lines.py` 225 of 225.
- `build.cmd` and `build.cmd full release`: BUILD SUCCEEDED (c81ee2f94).
- `saltests`: 662,604 checks, 0 failed (`cp526_tests.inc`), run on a1dfa5e55; the last commit changes no code they cover.
- The regression suite of 523 was not run. No UI string, menu or dialog changed: no `.slt` refresh.
- **By reading only:** shares with long names, `DeleteShare` and the computer name (the SHARE row passes on the old build too),
  server links, dragged text, PictView's message, the paths taken when memory is low, the rows "under 65001" of the table.

## Reviews (findings and what was done)

Two refute-first rounds (`fix-log.md`, *Review*): round 1 two MUST (packing refused because of the source folder's letters, UTF-8
bytes in an "ANSI" list), both fixed; round 2 no MUST, its one SHOULD (an empty folder stopped the pack) fixed after the
round and proven by PACK-EMPTY with a negative control. `codex` read the first version and gave seven more points, all but one
fixed here. `agy` was out of quota.

## Owed to a person (the lines added to the release checklist)

- One check in `manual-checks-owed-before-the-next-release`: dragging a path and a selection of the viewer with a real mouse.
- Add the CHANGELOG entry above.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

See `fix-log.md`: the policy and the quoted shell, CF_TEXT with UTF-8 bytes, a leak of stream names, the display conversion when
memory is low, the limit of the command line after COMSPEC changes, an icon handler that gives no location.

## New Inbox items (slug - title)

- move-into-an-existing-folder-loses-the-folder-streams - Moving a folder into an existing folder loses its own alternate streams
