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

## Translations

One changed text (`IDS_PACK_MARKNOTE`), written by hand for all 11 languages (pins, with the words for "target folder" each language file uses), `.origin`
set to `english_fallback`; dry run 1 gap of about 155 characters a language, 1,705 characters sent to DeepL, no validation failure, only this row
changed in every `.slt`, no control laid out anew; `slt --verify` byte-exact.
