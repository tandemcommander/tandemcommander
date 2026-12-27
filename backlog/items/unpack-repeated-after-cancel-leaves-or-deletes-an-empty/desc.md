---
title: Unpack and Undelete: no lost file after Cancel or Retry, no hang on a server
type: bug
status: in-progress
severity: 7
area: archives
source: review:558
who: agent
created: 2026-12-27
updated: 2026-12-27
verified: 2026-12-27 a1736cb45
effort: L
feature: 559
related: [undelete-retry-after-a-write-error-damages-the-file, unpack-to-a-server-that-stops-answering-hangs-the-window]
depends-on: []
reason: -
---

# Unpack and Undelete: no lost file after Cancel or Retry, no hang on a server

## Problem

An external program unpacks into a new target folder and the user presses *Cancel*: the program removes the folder again in the background, only the empty folders that were there at *Cancel* (feature 558). When the user starts the same unpack again within seconds, the second one takes the folder over. In that short time some rare cases end with an empty folder too many or too few. No file is ever lost: only empty folders are concerned.

**A document of the user is deleted (the most serious part, brought by features 557 and 558, not in 0.7.0).** While an external program unpacks, the user opens a file straight from the temporary folder `PACK*.tmp` in the target; then presses *Cancel*, saves the document and closes it. The clean-up in the background comes back for up to 5 minutes, lists the folder again and deletes the saved document, and any new file beside it, without a word.

Merged from `undelete-retry-after-a-write-error-damages-the-file` (Undelete can write a damaged file after Retry on a write error):

When writing a restored file fails (disk full, network share gone) and the user presses *Retry*, the target is opened again with `CREATE_ALWAYS`, which empties it, and the writing goes on at the old offset. The start of the restored file would then be zeros and nothing would say so.

Merged from `unpack-to-a-server-that-stops-answering-hangs-the-window` (Unpacking to a network server that stops answering hangs the main window):

When the target of an unpack by an external program is on a server that accepts the connection but no longer answers, the main window stops answering until the server is back or Windows gives up, which can take minutes. Nothing is shown and nothing can be cancelled.

## Evidence

Review 3 of feature 558 on `5aa4fc565` (severity 1 to 3, none a MUST), `specs/558-mark-target-only/fix-log.md`, *Review*:

- `src/arcmark.cpp` (`RemoveNewUnpackFolders`, `KeepNewUnpackFolders`): after a take-over the second *Cancel* lists the folders anew, so an empty folder the user made between the two goes too (3).
- The same functions and their callers in `src/fileswn7.cpp`: when the second unpack's path is refused, or its dialog is closed after the take-over, the folder taken over is forgotten and stays (3).
- The same folder typed another way (a drive path and the network path of the same place) is not recognised, so the empty folder of a successful second unpack can be removed (2).
- A successful second unpack into a parent of the pending folder leaves the empty folder of the first one (2).
- A folder made by the ended unpacker's last call after the list stays; a folder deleted and made again under a listed name goes (1).
- No automatic test calls `KeepNewUnpackFolders`, `RemoveNewUnpackFolders` and `AddNewFolder`; the probe rows NEW-again and NEW-twice do (1).

Independent verification of feature 558 on `6e67f70f2` (code `5aa4fc565`), 2026-12-27, own Debug and Release builds, local disk and `\\localhost` share; probes in `D:\tc558v\probe` (take them over into the probe folder of this feature):

- **DOC-L, DOC-N (x_doc): FAIL now, PASS in 0.7.0.** A document of `PACK*.tmp` open in another program at *Cancel*, saved 3 s later and closed, was deleted within 12 s; a new file beside it too. `RemoveTemp` / `RemoveAt` in `src/common/salzonerun.h` list the folder again at every try, up to 5 minutes.
- **x_new**, Debug and Release, local and server alike: TWICE, REFUSED, PARENT, REMADE and OTHERNAME = the cases of review 3 above, reproduced; **OTHERPROG** = new: a second copy of the program unpacks into the same new folder meanwhile and its empty folder is removed (its files stay).
- **SWAPNEW-L (x_link)**: the new target folder is renamed and another folder put in its place: 3 of 4 empty folders of the user in it are deleted, the one with a file stays.
- **LINKS-ok-L-M, LINKS-cancel-L-M (v_loss)**: a hard link in the target to a file of the user outside gets the mark on that file too, also when the unpack is cancelled (severity 1; repair it when a simple check of the link count is enough, otherwise record why not).
- What held and must hold again: more than 670 exchanges of folders for links during the clean-up without a lost file; answer to *Cancel* on a server within 0.26 s (0.7.0: 11.9 s); a file held on the server for 45 s with two more held connections: 0.25 s (before 558: 248.8 s).

Merged from `undelete-retry-after-a-write-error-damages-the-file` (Undelete can write a damaged file after Retry on a write error):

Found by reading in the independent verification of feature 554, at 5451dded9; NOT measured. `SafeFileCreate` stores `dwCreationDisposition = CREATE_ALWAYS` (`src/safefile.cpp:853`); after *Retry*, `SafeFileWrite` closes the file and calls `SalCreateFile` with that stored value, then moves to the old offset (about lines 1108-1125). Callers in the shipped plug-ins: Undelete (`src/plugins/undelete/restore.cpp:478`, `fs2.cpp:1146`, `fs2.cpp:1263`). In the code since the initial commit, not caused by 554.

Merged from `unpack-to-a-server-that-stops-answering-hangs-the-window` (Unpacking to a network server that stops answering hangs the main window):

Measured in the independent verification of features 554 + 555 with a loopback SMB folder behind a proxy that stops passing data: at fa9434590 and at 731b3b2a9 alike the window did not answer for the whole 100 s of the freeze, with and without a mark, also after *Cancel* of the unpacker, and went on when the server answered again. So the hang is older than 554. In a stand-alone run one `CreateFileW` on that folder returned only after 535 to 566 s (not measured in the program).

A folder that is gone (a deleted share, a removed `subst` drive) does not hang: the unpacker reports its error.

Which calls of the main thread wait here is not known yet; candidates by reading are the temporary list file and folder in the target (`src/pack1.cpp`), the clean-up after the unpacker, and the refresh of the panel.

## Expected

- After *Cancel* and a repeated unpack exactly the empty folders the two unpacks made are removed; an empty folder of the user stays in every case above.
- A refused or closed second unpack leaves the removal of the first one as it was.
- The decision which folder belongs to which unpack is a rule in `src/common/` with checks in `saltests`.
- After *Cancel* the program deletes only what the unpack itself made and what nobody has changed since: a file saved, changed or added after *Cancel* stays, and so does every folder that holds one. In doubt it stays. DOC-L and DOC-N pass, with a new file beside the document as well.
- OTHERPROG and SWAPNEW-L pass like the other cases: no empty folder of the user or of another copy of the program is removed.
- One simple rule for files and folders is better than a repair per case; a left-over temporary folder is a smaller fault than a deleted file of the user.

Merged from `undelete-retry-after-a-write-error-damages-the-file` (Undelete can write a damaged file after Retry on a write error):

After *Retry* the restored file is the same as without an error, or the restore ends with a message; a file with a lost start is never left as if it were good. First measured on the present build (a small volume filled during a restore, space freed before *Retry*).

Merged from `unpack-to-a-server-that-stops-answering-hangs-the-window` (Unpacking to a network server that stops answering hangs the main window):

- First the stacks of the main thread during the freeze are measured, for a custom command with and without `$(TargetPath)` and a predefined unpacker.
- While the server does not answer, the window of the program answers, says what it waits for, and the user can give up; the program can be closed. Giving up leaves no half-finished state that the next operation trips over, and no unpacked or existing file is lost.
- When the server answers again in time, the unpack ends as without the freeze.
- Slow but working servers behave as before.
- If the same wait in other operations (panel refresh, copy) has the same single cause, it is repaired there too; otherwise it is recorded with what was measured.

## Decisions

- Everything has to be repaired and working (the maintainer's words: "vsechno musi byt opravene a funkci") (2026-12-26)
- It does not matter when the work ends; everything has to be repaired, stability and security come first (the maintainer's words: "neni dulezite kdy skoncime, je dulezite aby vse bylo opraveno, stabilita a bezpecnost je na prvnim miste") (2026-12-26)
- The remaining repairs of the batch are one item and one run and are not split (the maintainer's words: "cilem puvodniho spojeni polozek bylo aby se polozky nerozdelovaly") (2026-12-27)
- No long testing that leads nowhere: repair what is broken and do what was planned (the maintainer's words: "tvuj ukol neni cele odpoledne provadet testy, ktere nikam nevedou", "Proste oprav to co mas, to co jsi rozbil oprav, to co bylo naplanovane udelej") (2026-12-27)

## Approach

Hand the first list (the `CSalZoneRemover` objects) over to the second unpack instead of the path only; forget the folders taken over only when the second unpack really starts; compare the folders by identity (`src/common/salsamefile.h`), not as typed.

One feature, one run, in this order: the clean-up after *Cancel* (the document first), Undelete after *Retry*, the server that stops answering. The first and the last part share the code of the unpack, the builds and the network probes.

**Clean-up after Cancel - one simple rule in place of the code per case** (it replaces the approach written with review 3: no hand-over between two unpacks):

- The content of the temporary folder is listed once, when the processes of the unpacker have ended, with the number, size and times of every file. A later try deletes only a file of that list which is still the same one and unchanged; everything else stays, and so do the folders that hold it.
- Of the new target folder the program removes only the folders it made itself, by their number and only when empty. Empty folders the unpacker made in the target are left alone.
- A second unpack into the same place only stops the pending clean-up of the first one; nothing is taken over. An empty folder too many may stay in rare cases; that is accepted here, a deleted thing of the user is not. This takes the place of "exactly the empty folders ... are removed" and "a refused or closed second unpack leaves the removal of the first one as it was" in *Expected*.
- The code for the hand-over (`KeepNewUnpackFolders` and what belongs to it in `src/arcmark.cpp`) goes away or shrinks to that stop. The code should be smaller after the change.

**Undelete** (`SafeFileWrite` in `src/safefile.cpp`): *Retry* opens the file with `CREATE_ALWAYS`, which empties it. Open the existing file without emptying it and check that it still holds the bytes written so far; otherwise end with an error. In the same function `dlgRet |= DIALOG_SKIP` uses a variable that was never set (since the initial commit); repair it too.

**Server that does not answer**: one short measurement of the stacks first. By reading, `PackMakeExtractTmpDir` in `src/pack1.cpp` makes the temporary folder in the target on the main thread. The work in the target moves to the thread the mark already has, with the wait window and *Cancel*.

**Tests in proportion**: while working only the tests of what changes; the whole set of checks and probes once, at the end. No repeats of a passing probe, no runs of old versions as a control unless a row fails and the cause is not clear. The probes `x_doc`, `x_new`, `x_link` in `D:\tc558v\probe` can be taken over as they are.

## Log

- 2026-12-27 — created (source review:558)
- 2026-12-27 — moved to Next position 1
- 2026-12-27 — moved to the top of Next: a fault brought by the batch is repaired in the batch (maintainer 2026-12-26); findings of the verification of 558 are added first
- 2026-12-27 — added to Problem
- 2026-12-27 — added to Evidence
- 2026-12-27 — added to Expected
- 2026-12-27 — added to Problem
- 2026-12-27 — added to Evidence
- 2026-12-27 — added to Expected
- 2026-12-27 — added to Problem
- 2026-12-27 — added to Evidence
- 2026-12-27 — added to Expected
- 2026-12-27 — added to Approach
- 2026-12-27 — added to Decisions
- 2026-12-27 — merged with undelete-retry-after-a-write-error-damages-the-file, unpack-to-a-server-that-stops-answering-hangs-the-window to save runs; severity 7: a saved document of the user is deleted; maintainer 2026-12-27
- 2026-12-27 — added to Approach
- 2026-12-27 — added to Decisions
- 2026-12-27 — Approach: one simple rule for the clean-up, tests in proportion; the words of the maintainer added to Decisions
- 2026-12-27 — verified at a1736cb45: DOC-L, DOC-N, OTHERPROG, SWAPNEW measured on the same sources today; CREATE_ALWAYS after Retry and the calls on the main thread read at HEAD
- 2026-12-27 — run started, feature 559
