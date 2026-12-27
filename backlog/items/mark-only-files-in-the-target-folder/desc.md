---
title: Mark only files unpacked into the target folder; Cancel on a server hangs the window
type: bug
status: in-progress
severity: 6
area: archives
source: review:557
who: agent
created: 2026-12-27
updated: 2026-12-27
verified: 2026-12-27 1f19a3b04
effort: L
feature: 558
related: [added-unpacker-waits-while-the-target-is-searched-for-links, unpack-to-a-server-that-stops-answering-hangs-the-window]
depends-on: []
reason: -
---

# Mark only files unpacked into the target folder; Cancel on a server hangs the window

## Problem

The marking of files that an external program unpacked from an archive with the *Mark of the Web* (features 554, 555, 557; not released) follows files to many places: the target, the folder of the archive, every folder the command names, places a file is moved to, links in the target. That needs about 4,000 lines (a reader of command lines for cmd, PowerShell and the C runtime, a watch of whole volumes, tracking of moved files) for rare commands, and nearly all findings of fourteen independent reviews were in it.

The verification of 557 on `main` still found faults, among them a new one that is worse than what 557 repaired: *Cancel* while a file on a server is held makes the main window stop answering for four minutes.

The maintainer decided to simplify: only files in the target folder get the mark; the program stops looking at the other places.

## Evidence

Independent verification of 557 at 8b3984b68, Debug x64 (`D:\tc557v\report.md`); the comparison builds are 731b3b2a9 (the behaviour of 0.7.0) and 618b2aaa3 (`main` before 557). 8,000 small files, network = loopback SMB.

**1. The window hangs after Cancel on a server** (new with 557, severity 5 to 6; measured 2 of 2, 244 s and 241 s, the same stack in 12 of 12 samples, 14 of 14 in a small test program): files of a target on a share get the mark, the server does not answer for one of them (an unanswered oplock), *Cancel*. The stack of the main thread: `PackWaitForMark` (`src/pack3.cpp:1773`) - `CArchiveMarkRun::Cancel` (`src/arcmark.cpp:419`) - `CSalZoneProgress::Cancel` (`src/common/salzonework.h:49`) - `NtCancelSynchronousIoFile`, which does not return until the SMB client gives up. The way out after 3 to 4 s (`src/pack3.cpp:1779-1783`) is never reached. The probe row `STUCK` of 557 missed it because its target is local (`mark557_probe.ps1:358`).

**2. The window freezes after Cancel while the unpacker runs, or when the unpacker ends with an error** (older, the same in 0.7.0; measured): target on a share, part or most of 8,000 files in the temporary folder: 3.5 to 11.5 s now, 3.4 to 10.5 s at 731b3b2a9; 0.5 s at most on a local disk. `HasDroppedTemp()` (`src/pack1.cpp:694-695`) is true only after a *Cancel* of the marking; otherwise `RemoveTemporaryDir` (`src/salamdr3.cpp:1245`) deletes file by file on the main thread.

**3. Files without the mark on a server with 12 unpacks at once: a fault of the test, not of the program.** All ran in one process and shared the name of the marker file (`src/common/salzonewatch.h:98, 196`: process number and tick): 174 of 1,600 runs with missing marks; with a name of its own for each 0 of 1,600, in 12 processes 0 of 1,200. The program runs one unpack at a time. If two markings can ever run in one process, the name has to be unique.

**4. A hard link in the unpacked files to a file of the user** (severity 1; measured): the user's file gets the mark, its content, attributes and times stay (`SalZoneMarkFolder`, `src/common/salzonework.h:727`). tar and 7-Zip refused to make such a link from an archive; a script made it.

**5. `CHANGELOG.md:34`** says about 2 ms per file on a network; measured 2.6 to 3.4 ms (Debug only).

What 557 repaired and must stay (measured in the same verification): the longest time without an answer while 8,000 files get the mark is 0.05 s on a local disk and 0.06 s on the network (before 9.8 and 56.9 s); all 35 rows of its probe pass; 140 command cases run exactly as in 0.7.0; nothing outside the temporary folder was removed, also with links swapped in during the removal (73 rounds, 834 exchanges); stricter marks stay, weaker ones are replaced.

Not verified there, owed by this item and its verification: a FAT / exFAT target, the policy that forbids the mark, ReFS, volume mount points, the built-in plug-ins from the panel, the Release build, every sentence of `PRIVACY.md` and `CHANGELOG.md` about the mark, the older probes on the final code.

## Expected

- Files an external program unpacked into the target folder, sub-folders included, get the mark of the archive. Files that it, or a script it runs, writes to any other place do not, and the program does not look there: not at the folder of the archive, not at folders the command names, not at places a file is moved to.
- The code that served only the other places is removed, with its tests and probe rows: the reading of command lines (`src/common/salcmdpaths.h`), the list of named places, the search for files moved out of the target, the watch of whole volumes where it is not needed for the target. What stays is smaller and is described anew in the feature's record.
- The main window answers all the time, on a local disk and on a server: while files get the mark, after *Cancel* in every phase (also while the unpacker still runs and its temporary folder has to go), when a file is held, when the server is slow to answer. No row over 0.5 s. No call that can wait for a server is made on the main thread for it, the call that cancels one included.
- *Cancel* and closing the program are safe as after 557: no file is left without the mark silently, nothing outside the temporary folder is removed, the temporary folder does not stay, no thread or process is left.
- Every file in the target gets the mark also on a server, with several unpacks at once, and when the script renames or replaces the target folder itself; where that cannot be reached, the user gets the message.
- The user's command runs exactly as in 0.7.0; no file, folder or disk is kept open so that a script could not rename, move or delete it.
- `PRIVACY.md` (*Where an unpacked archive came from*), `CHANGELOG.md` and the program's texts say what is true after the change: only the target folder.
- Tests and probe rows for all of this, among them a held file on a server with *Cancel* in every phase; the probes of 554, 555 and 557 pass with the rows of the other places changed to "no mark".

## Decisions

- Only files in the target folder get the mark; the program stops watching the other places (the maintainer's words: "Zjednoduseni akceptuji, implementuj jej!", to the proposal: "značkovat jen soubory v cílové složce a přestat sledovat ostatní místa. Bylo by to jednodušší a spolehlivější, ale soubory, které skript uloží jinam, by značku nedostaly") (2026-12-27)
- Accepted with it: files a command writes to a folder it names, or to the folder of the archive, do not get the mark any more; files a script writes to a folder of its own did not get it before either (2026-12-27)
- Everything has to be repaired and working (the maintainer's words: "vsechno musi byt opravene a funkci") (2026-12-26)
- It does not matter when the work ends; everything has to be repaired, stability and security come first (the maintainer's words: "neni dulezite kdy skoncime, je dulezite aby vse bylo opraveno, stabilita a bezpecnost je na prvnim miste") (2026-12-26)

## Approach

Proposals, not decisions of the maintainer:

- Remove first, then repair what is left; a smaller design is worth more than one that keeps old parts "just in case".
- Links (junctions, symbolic links, mounted volumes) that lie inside the target lead to another place. The plain reading of the decision is that what is written through them is not followed and gets no mark; a target that is itself reached through a link is the target. State what is chosen in `PRIVACY.md` and in the record. The search of the whole target for links goes away with it, see the related item.
- How the files of this unpack are found in the target is open: a watch of the target alone, or a search of the changed files after the end. Weigh a big target (238,000 folders took 30 s to search on a server), a target renamed by the script, changes a server reports late or not at all, ReFS.
- The temporary folder: 557 already removes it on a thread of its own after *Cancel* of the marking; the same way serves *Cancel* while the unpacker runs.

## Notes

- The rows of the verification: `D:\tc557v\probe` (`v_life.ps1`, `v_loss.ps1`, `v_mark.ps1`, `v_cmd.ps1`), logs in `D:\tc557v\log`, report `D:\tc557v\report.md`. The folder is outside the repository and is removed at the end of the batch; copy into the feature's `probe/` what the run needs.
- Severity 6: the window hangs for minutes, after which it answers again; no data are lost. Not released.

## Log

- 2026-12-27 — created (source review:557)
- 2026-12-27 — edited Decisions
- 2026-12-27 — moved to Next position 1
- 2026-12-27 — edited Evidence
- 2026-12-27 — verified at 1f19a3b04: measured at 1f19a3b04: window blocked 3.8 to 11.9 s after Cancel on a network folder, one CancelSynchronousIo 238 s
- 2026-12-27 — run started, feature 558
