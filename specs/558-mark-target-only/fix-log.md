# Fix log: 558-mark-target-only

## Before (build of `1f19a3b04`, Debug x64, 2026-12-27)

`v_life.ps1` of the verification of 557, 8,000 files, target on `\\localhost\D$`; "gap" = the longest time the main window did not answer:

| Row | Result |
|---|---|
| C-tp-N-part (Cancel, a third unpacked) | FAIL, gap 3,766 ms |
| C-tp-N-late (nearly all unpacked) | FAIL, gap 10,479 ms |
| C-7z-N-late (the predefined 7-Zip) | FAIL, gap 11,902 ms |
| HELD-tp-N (a file held on the server) | PASS twice today (gap 36 and 42 ms); 241 and 244 s in the verification |
| LIFE | PASS |

`hang.exe` (stand-alone, one file held through an oplock over the loopback server): one `CancelSynchronousIo` returned after 238,062 ms with
error 121. The cause is there; whether the program meets it depends on the state of the connection.

`probe/facts558.cpp`: a folder is found by its number after a rename (locally; error 87 after its removal; error 123 over the network); 0 of 300
files made after a folder have an older change time than the folder.

## After (the final code `5aa4fc565`, 2026-12-27)

8,000 files, target on `\\localhost\D$`, the longest time the main window did not answer:

| Row | Before | After |
|---|---|---|
| *Cancel*, a third unpacked | 3,766 ms | 250 ms |
| *Cancel*, nearly all unpacked | 10,479 ms | 248 ms |
| *Cancel*, nearly all unpacked, the predefined 7-Zip | 11,902 ms | 247 ms |
| a file held on the server, *Cancel* while it runs / while it marks / no *Cancel* | up to 244 s (verification of 557) | 249 / 251 / 23 ms |
| the worst of all 63 rows (local, `C-7z-L-mark`) | - | 265 ms |

About 250 ms is the longest time the program waits for the removal of the temporary folder before it goes on without it.

| Check | Result |
|---|---|
| `mark558_probe.ps1`, 8,000 files | 63 PASS, 0 FAIL (`probe/result_after.txt`) |
| `mark557_probe.ps1` (other places changed to "no mark") | 34 PASS, 0 FAIL |
| Older probes: 554 (157 rows + 7 rows LONG), 524 (79), 204 (22), 176 (12), 153 (11), 113 (37), 093 (63 command line, 29 password), 479 (28), 492 (12) | 0 FAIL. Three first ran with the temporary folder on a disk without short (8.3) names, which their rows need: 11 rows of 554 (`X-dosfull`, `X-dosfile`, `VIEW`) and 8 of 524 failed, 204 was not driven; with the usual folder all pass. One row of 113 (`i_mixed`) reached the time limit of the probe once with the right content of the archive; four repeats pass (cause not known, the ZIP plug-in is not changed here). 093 `dialogs_probe.ps1` was not repeated: no dialog changed |
| Windows Sandbox (`mark557_sbx.ps1`), Release x64: ReFS, exFAT, mounted volume, a root that may not be listed, the policy that forbids marks | `saltests` 11,702 / 11,699 / 11,702 checks, 0 failed; 24 rows PASS, 0 FAIL; FIXEDNET NOT DRIVEN there (no network path; it passes on the real machine). Four rows needed the second try: tar ends with exit code 1 on ReFS now and then (`probe/result_sandbox.txt`) |
| `build.cmd full` Debug, `build.cmd full release` (own folder), `translator.vcxproj` Release Win32 from scratch | succeeded |
| `saltests` | 791,687 checks, 0 failed |
| all `tools/check_*.py`, `tools/test_*.py`, `check_runtime_deps.py` on both trees | 0 findings |

The scripts of the verification of 557 (outside the repository) on the same build:

- **The user's command as in 0.7.0** (140 cases: command, folder, environment, result): 69 the same, 47 differ only by the marks, 24 only by the random number in the name of
  the temporary folder. An archive without a mark gave no mark anywhere. When the script renames or replaces the target, the two messages ("... is invalid", "Unable to move
  unpacked files ...") are those of 0.7.0 (`probe/result_070.txt`); the temporary folder that stayed there in 0.7.0 goes when the archive has a mark.
- **The built-in plug-ins from the panel** (F5, view, a single file; local, network): 55 PASS, 6 FAIL, all in the rows for RAR, and the same in 0.7.0: the test archive has one file
  where the script expects three. Not a defect.
- **Marks of the unpacked files** 13 PASS, 0 FAIL. **Files of the user behind links**: 9 PASS, 2 FAIL (LINKS-ok-L-M, LINKS-cancel-L-M): a file with a second name (hard link)
  elsewhere has the mark under that name too, because it is the same file. The same as in 557, and `PRIVACY.md` says so.

Size (SC-005): the seven files 4,130 -> 2,870 lines.

**FR-013 / not reached**: nothing of *Expected* is left out. What a person could still try: nothing that the probes do not do; no line was added to the release checklist.

## What was changed

- `salzonework.h`: *Cancel* only sets a flag; a thread of its own per worker calls `CancelSynchronousIo` until the worker has gone, so nobody waits
  for that call. One walk (`SalZoneWalk`) serves the target, the temporary folder and a moved target.
- `salzonewatch.h` / `salzonerun.h`: written anew for one target. The root of the volume or share is watched, because an open folder cannot
  be renamed through its parent and the command must run as in 0.7.0; only changes in the target are kept, and those that say where the
  target itself went.
- `arcmark`: every unpack by an external program has a thread; preparing, marking and removing the temporary folder happen there, with the
  wait for the unpacker that was told to end. The main thread waits for the removal 250 ms at most.
- `salcmdpaths.h` and the parts that served other places are gone, `mark558_tests.inc` replaces `mark557_tests.inc`.
- The search for links of the item `added-unpacker-waits-while-the-target-is-searched-for-links` is gone with it: a link in the target is not followed.

The artifacts of the plan (`plan.md`, `research.md`, `data-model.md`, `tasks.md`) were written directly in the layout of the skills; the consistency check
(every FR has a task, no binding decision contradicted) was done by reading, not by `speckit-analyze`.

## Attempts and facts met on the way

1. `new (std::nothrow)` does not compile in `src/common` headers with the Debug `new` macro of the core: `try` / `catch` around a plain `new`.
2. The tests read the archive's mark after the test had deleted the archive: the mark is read by `Prepare` now, the tests write it back before.
3. On a server a target moved to another folder under another name was taken for deleted, silently. A server reports REMOVED and ADDED with
   nothing that connects them; now the next 8 added names are candidates, each asked for its file number, and *deleted* is believed only when no
   change was lost and every candidate was read.
4. `ReadDirectoryChangesW` called straight on a share (a test switch only) ended with error 234 (ERROR_MORE_DATA); after the refused
   `ReadDirectoryChangesExW`, which the program always calls first, it works in every run. The cause is not known. Its effect would be "lost", that is
   the search by time. The round of the tests without numbers leaves the network out; the round before it has no numbers over the network anyway.
5. The helper `agy` gave no answer the first time (it asked for a command it may not run).
6. `agy` a second time: 14 minutes without an answer. Nothing of it was used.
7. The new probe, row HELD-tp-run: when another program held files of the temporary folder while it was removed, the emptied folder stayed for good
   after they were let go. `RemoveTemp` tries again now while something stays: after 0.1 s, then with growing pauses up to 5 s, 5 minutes in all,
   and only while the folder has the same number; the end of the program stops it. Test `TestZoneHeld558`; the row: folder stayed 90 s -> gone in 2 s.
8. Reading the code for it: the thread that ends the calls of a worker could end the next call of the same thread, already in the removal of the
   temporary folder (a window of microseconds; the effect would be an item that stays). The worker now waits until such a call is over
   before it goes on.
9. The rows `*-cwd-run` first ran a script in a working folder on a server; `cmd.exe` cannot do that and goes to the folder of Windows. The script
   names the folder now. (Nothing was written there: the user may not.)
10. Windows Sandbox, `saltests --zone558`: 5, 21 and 7 of about 11,790 checks failed on a mounted volume, on the same with a root that may not be listed,
    and on ReFS. All were wrong expectations of the tests, none an unmarked file: (a) no loopback share there, where the test wanted
    one; (b) where the root cannot be listed there is no watch and the target is searched by the time, as designed; (c) ReFS refuses
    `ReadDirectoryChangesExW` (measured by a small program there: the first call fails, NTFS gives the numbers), so a file only moved to another folder
    of the target gets the mark, as on a server; (d) two runs one right after the other fell into one step of the time of ReFS. Tests corrected: 0 failed
    of 11,698 / 11,696 / 11,699.
11. The target folder the program had made itself stayed after *Cancel* or an error of the unpacker on a server (review 1, MUST): it was removed on the
    main thread, before the temporary folder in it was gone. `RemoveNewUnpackFolders` waits for that on a thread and removes only empty folders;
    a new unpack to the same place ends it first (`KeepNewUnpackFolders`). Probe rows NEW-*: before (Release of `62f92cb80`) 4 of 9 rows FAIL, the
    folder there after 20 s; after 9 of 9 PASS. Test `TestZoneNewFolders558`.
12. The first run of the NEW rows was ended by a time limit of the calling script that was too short; the probe then finished by itself and restored
    the registry key (compared with the backup: identical).

## Findings fixed on the way (severity 5 or less)

- **"Moving directory ... Access is denied" in an unpack to a server** (severity 4, already in 0.7.0): the move out of the temporary folder was refused now and
  then and waited for an answer; *Retry* helped. Measured without the program (tar and `MoveFileW` over `\\localhost\D$`): 20 of 55
  unpacks had one refused folder, all let go within 51 ms; 0.7.0 itself: 3 of 25 unpacks. The worker tries such a folder again, 10 times after 50 ms, only
  for a source on the network and only for a folder. The first version of this fix had no effect (`MoveFiles` did not set `SourcePathIsNetwork`)
  although 20 of 20 unpacks passed. A row that waits for chance proves nothing (40 of 40 on the old build too), so MOVES holds a file of one folder
  itself until 150 ms after the move began: before (Release of `62f92cb80`) 0 of 5 unpacks without the question, after 5 of 5.

## Review

**Review 1** (independent agent, on `62f92cb80`): 1 MUST, 4 SHOULD, 3 NOTE. Right: the maintainer's decisions, the threads and their handshakes, the texts;
6 of its 7 mutants were caught.

| Finding | Done |
|---|---|
| M1 the new target folder stays after *Cancel* or an error on a server; its removal on the main thread took up to 2,000 ms | attempt 11 |
| S1 no test covers the check that a folder turned into a link is left alone while the watch works | `TestZoneTarget558` does it with and without the temporary folder; the mutant now fails 3 checks |
| S2, S3 `CHANGELOG`: "about 2 ms" on a network folder, "*Cancel* works at once" | "2 to 5 ms"; "the window answers at once" |
| S4 proof incomplete (rows TWO, ELSE, HELD-cwd-run, comparison with 0.7.0) | section *After* |
| N1 the file number -1 of ReFS means "not known" | taken as 0 everywhere |
| N2 a file changed only through memory mapping with the same size gets no mark (not new); N3 one attempt to remove the temporary folder when the program ends | left: severity 1, no loss |

**Review 2** (a new independent agent, on `0e8935f6a`; it ran `RemoveNewUnpackFolders` in a program of its own, locally and over the network): 0 MUST, 3 SHOULD,
5 NOTE. The three are in the code made for M1 of review 1.

| Finding | Done |
|---|---|
| S1 (severity 4) the empty folders were listed only when the temporary folder was gone: an empty folder the user made meanwhile went with them | listed right after *Cancel* (`CSalZoneRemover::List`), only those are removed later (`Remove`). Test `TestZoneNewFolders558`, row NEW-held |
| S2 (3) *Cancel*, the same unpack again, *Cancel*: nobody removed the new folder | the second unpack takes over the folders and the temporary folders of the first. Row NEW-twice |
| S3 (3) a failed unpack by a plug-in could wait for the temporary folder of an earlier, unrelated unpack | `KeepNewUnpackFolders` forgets it before every unpack |
| N1 (2) the pending removal can delete the folder between the check of the path and the start of the unpack (milliseconds) | left: the unpack then says that the folder is not there, nothing is lost |
| N2 (1) no test of the number -1 | added |
| N3 (1) paths are compared as typed; 200 ms of waiting for each task | 200 ms for all; the comparison is left |
| N4, N5 (1) `quickstart.md`, error 50 (here 123) for a search by the number over the network, formatting | corrected; both errors mean "not possible there" |

**Review 3** (a third independent agent, on `5aa4fc565`, the final code): **0 MUST**, 2 SHOULD (severity 3), 5 NOTE. All concern an empty folder too many or too few when
the same unpack is started again within the seconds the removal of the first one takes; no file can be lost. Checked and right: the remover against the former function (150 rounds
under AddressSanitizer), lifetimes, no memory, the callers, the maintainer's decisions, the texts.

| Finding | Done |
|---|---|
| S1 (3) after a take-over the second *Cancel* lists anew: an empty folder the user made between the two goes; S2 (3) a refused path or a closed dialog after the take-over: the folder stays; N1 (2) the same folder typed another way; N2 (2) a parent of the pending folder; N3, N4 (1) a folder made or replaced just at the list; N5 (1) no automatic test of the three functions | by the maintainer's rule for a round with only severity 1 to 3 the code is not changed any more: one Inbox item, `unpack-repeated-after-cancel-leaves-or-deletes-an-empty` |

## Translations

One changed text (`IDS_PACK_MARKNOTE`), written by hand for all 11 languages (pins, with the words for "target folder" each language file uses), `.origin`
set to `english_fallback`; dry run 1 gap of about 155 characters a language, 1,705 characters sent to DeepL, no validation failure, only this row
changed in every `.slt`, no control laid out anew; `slt --verify` byte-exact.
