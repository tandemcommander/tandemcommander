---
title: The window freezes while files from an external unpacker get the mark
type: bug
status: in-progress
severity: 5
area: archives
source: review:555
who: agent
created: 2026-12-26
updated: 2026-12-27
verified: 2026-12-27 1c6f9aeaf
effort: L
feature: 557
related: []
depends-on: []
reason: -
---

# The window freezes while files from an external unpacker get the mark

## Problem

After an external program has unpacked an archive that carries the *Mark of the Web* (features 554 and 555), the program gives the mark to the files on the main thread, when the wait window is already closed. With many files the main window does not answer, nothing is shown and nothing can be cancelled: 1 to 2 seconds for 8,000 files on a local disk, 20 to 45 seconds on a network folder. Before feature 554 the window always answered.

The independent verification found more faults of the same marking: the mark is lost on ReFS / Dev Drive after a rename of letter case only, files the user saves into the target folder meanwhile get the mark, files unpacked outside the target or through a junction do not get it, and a mark that cannot be written is not reported to the user.

## Evidence

Independent verification of 554 + 555 at fa9434590, Debug x64, compared with 731b3b2a9 (the last commit before 554). Everything else passed: 554 probe 163 of 163, probes 204, 176, 153, 113, 524, 093, 479, 492 without a FAIL, 72 custom commands with and 72 without a mark run as before.

**1. The window does not answer** (measured; 8,000 small files, marked archive, network = loopback SMB):

| Route | Local | Network |
|---|---|---|
| custom command without `$(TargetPath)` (555, the watch) | 2.3 s | 44.7 s |
| custom command with `$(TargetPath)` (554) | 1.4 s | 20.0 s |
| predefined external 7-Zip (554) | 1.2 s | 20.0 s |
| built-in ZIP, 7-Zip, TAR plug-ins | answers | answers |

At 731b3b2a9 no route stopped answering for more than 0.25 s. Causes: `PackExecute` (`src/pack3.cpp`, function at about line 2023) calls `watch->Finish()` on the main thread after `PackRunArchiver` has closed its wait window; `MarkFilesOfArchive` does the same at `src/pack1.cpp:690` and `:1020`. The watch also marks files of new folders twice (`MarkEntry` after `MarkChanged` in `src/common/salzonewatch.h`, read): 11.1 s for nested files, 6.5 s for the same number in one folder.

**2. ReFS / Dev Drive** (measured with the watch alone in Windows Sandbox): `tar -xf a.tar & ren Pkg pkg` leaves 8 of 8 files without the mark, silently. ReFS reports the old name of such a rename and never the new one; `Store` / `Take` keep the entry in `Gone` and nothing brings it back.

**3. Files of the user** (measured): a document saved the way Word saves it, an edited script, a log and a new program that ANOTHER program wrote into the target while the unpacker ran got the mark, 4 of 4. Protected View and blocked scripts follow. It matters most when the target is *Documents* or the root of a drive.

**4. Files without the mark** (measured): a command that writes to `$(ArchivePath)` while another target is chosen: 9 of 9; a command with a fixed folder of its own: 9 of 9; files written through a junction that is in the target: 3 of 9.

**5. No message** (measured): where the permissions deny writing the stream (error 5) the file stays without the mark and only `TRACE_E` says so (`src/arcmark.cpp:122`, `:184` and `CArchiveMarkScope::FileCreated`); a user of a Release build learns nothing.

**6. Folder times** (one comparison, NOT settled): in the first of the two comparisons of marked archives the modification time of some folders of the target was *now* with 555 and the stored one at 731b3b2a9 (10 of 72 cases, also a case in which the unpacker could not be started). The verifier found later that its tool took the first snapshots of the old build too early, which may be the whole explanation. Measure it again.

**7. Built-in plug-ins** (measured): marking makes an unpack to the network folder 11 to 13 s longer (38 to 54 s before it) for 8,000 files; the window answers and shows the progress.

## Expected

- The main window answers while files get the mark, on every route; what goes on is shown when it takes longer than a moment (the wait window of the unpacker stays, or the usual one), and it can be cancelled. Cancel never leaves files without the mark silently.
- With 8,000 files no route stops answering for more than 0.5 s, local or network; a server that stops answering while files get the mark does not hang the window.
- Closing the program, a second unpack and the refresh of the panel while files get the mark are safe; nothing in the target is opened by the program as if it were already marked.
- On ReFS a rename of letter case only keeps the mark; in doubt the folder is searched.
- Files that other programs of the user wrote do not get the mark wherever the two can be told apart. Where they cannot, security goes first, the file gets it, and that is said where the user sees it.
- Files a command writes to the archive's folder or through a junction of the target get the mark. A command that writes to a fixed folder of its own is covered as far as its command says where; what stays open is stated.
- When the mark could not be written, the user is told once per unpack, with the count, in all languages; a disk that cannot hold marks at all (FAT, exFAT) gives no message.
- Folder and file times, contents, exit codes, existing files, Cancel and the messages of the unpacker stay as at 731b3b2a9; an archive without a mark costs nothing.
- The time the marking takes is measured before and after; the double marking is gone; a cheaper way for the built-in plug-ins on a network folder is looked for.
- New probe rows for all of this: thousands of files, the time the window does not answer, writing by another program meanwhile, junction, denied permissions, ReFS (Windows Sandbox).

## Decisions

- Everything has to be repaired and working (the maintainer's words: "vsechno musi byt opravene a funkci") (2026-12-26)
- It does not matter when the work ends; everything has to be repaired, stability and security come first (the maintainer's words: "neni dulezite kdy skoncime, je dulezite aby vse bylo opraveno, stabilita a bezpecnost je na prvnim miste") (2026-12-26)

## Log

- 2026-12-26 — created (source review:555)
- 2026-12-26 — added to Decisions
- 2026-12-26 — moved to Next position 1
- 2026-12-27 — blocked: ten independent reviews rejected the fix; the last two findings (a named folder or file that is renamed, a rename by letter case only) are repaired and tested in fd6641de5 but not yet reviewed; next: one review, then the final measurements listed at the end of the fix-log (feature 556, branch 556-mark-without-freeze)
- 2026-12-27 — Decisions corrected: the words 'a documented limitation is not a repair' were the recording session's, not the maintainer's
- 2026-12-27 — unblocked: continued in a new run, all of the batch has to be repaired (see Decisions); the work and the record are on branch 556-mark-without-freeze (its tip 530d89294, fix-log section on what is left): carry it over, then one review of the whole and the final measurements
- 2026-12-27 — verified at 1c6f9aeaf: sites unchanged since 618b2aaa3 where the probe of 556 measured up to 64 s without an answer
- 2026-12-27 — run started, feature 557
