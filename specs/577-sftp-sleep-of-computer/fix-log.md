# Fix log - feature 577

Backlog item `sftp-sleep-of-the-computer-ends-a-transfer`. HEAD at the start: 4788dbd9b.

## Point 1: the sleep

Rows `sleep-*` of `hostile_packets_server.py`; the server stops the client (`NtSuspendProcess`) in the middle of a wait. The time-out is 1 s, 0.4 s of it are used, the client stands still for 3 s.

| Row | before | after |
|---|---|---|
| `sleep-mkdir`, `sleep-read`, `sleep-upload` (the answer comes 0.4 s after the sleep) | time-out after 3.4 s, at the first look | whole |
| `sleep-dead` (no answer) | 3.4 s | ends after 4.2 s: the 0.6 s that were left |
| `sleep-dead-again-and-again` (1.2 s of sleep and 0.4 s awake, in turn) | 1.6 s | ends after 3.5 or 4.9 s: the time awake adds up to the time-out |
| `sleep-after-crumbs` (see *The consultants*) | 6.3 s with the first version | whole |
| `sleep-stop` (time-out 2 s, *Cancel* 0.3 s after the sleep) | time-out after 3.4 s | stopped after 4.5 s, 0.8 s after the cancel |

A server that wants to stop a client which has given up already is no fault of the row: the helper ends quietly then.

## Point 2: another local file

`probe/sftp577_probe.ps1` with `server577.py`, which exchanges the local file when the program closes the file of the server (its own is closed by then), or at the next question for the size.

| Row | before | after |
|---|---|---|
| REPLACE-OTHER | **the file of somebody else took the place of the old one**, nothing told | the old file stays, the other one too; "the local file has changed in the meantime" |
| MOVE-OTHER | **source removed**, here is the other file, nothing told | the source stays; "the local copy could not be confirmed complete" |
| MOVE-REPLACE-OTHER (exchange while the server is asked) | **source removed** | the source stays, told |
| REPLACE-PLAIN, MOVE-PLAIN, MOVE-REPLACE-PLAIN | PASS | PASS |

For the third row the local file is looked at after the question to the server now; before it was the other way round.

Two mistakes of the probe itself on the way: the exchange at the first `stat` came before the download (it waits for the close of the file now), and a list with one name was read as a text.

## The consultants on the finished change (agy, codex; one question each)

| Claim | Found | Done |
|---|---|---|
| a sleep can still end a wait through `Crumbs`: it counted 1,000 ms, and little may be left there (codex) | true: row `sleep-after-crumbs` (3.6 s of crumbs, then a sleep) ended after 6.3 s | a sleep counts as one look, 100 ms; the row passes. A dead connection still ends: the time awake adds up |
| on FAT and exFAT the number belongs to the place in the folder, so a new file there has it, also with another size or date (both) | true (`WeakIds` of 107) | `SftpIsOtherFile`: there size and date are compared too; the date only when this download has set it (else it can change at the close, and a good download would fail). 12 checks in the harness; no FAT disk was at hand: NOT DRIVEN |
| the clean-up could delete the file of somebody else when its rights change while the box is shown (codex) | true, far-fetched | a file found to be another one is not touched any more |
| *Cancel* during a slow look at a network drive did not stop the removal (codex) | true | asked once more directly before the removal |
| after the replacement the identity is read by the name: an exchange in that instant passes (codex) | true; no round trip lies between, and a file system may give the file another number by the replacement | limit |
| the file on the server can change while the local one is looked at (codex) | true; the look takes far less than the round trip of the removal itself, which has the same gap | limit |
| a defragmenter of FAT moves the entry, and a good download fails (codex) | the old file and the source stay, the user is told | limit |
| waiting, cancel, messages, other file systems | none | - |

## Review

One independent review (refute-first): no MUST, no SHOULD, four NOTE of severity 1-2. It built the link with only one half of the change each: both halves are needed, and the rows show it. Own rows, all as expected: the
server gone during the sleep, *Cancel* inside a sleep and between sleeps, two sleeps in one wait, three in one upload, a computer that is never awake for a whole look (ends through `Crumbs` after 22.7 s). The calls of
point 2 on NTFS, SMB and the file system of WSL: always "the same file".

- NOTE: a comment of the suite stood two lines too high: moved.
- NOTE: no row of the suite covers the end through `Crumbs` alone; it takes 23 s, longer than the suite lets a client live. Shown once by the reviewer, kept so.
- NOTE: FAT and exFAT are not driven: a line in the checks before the release.
- NOTE: a file system that gives a file another number at each open would refuse a good download over an old file, with a message and without a loss. None is known; *Move* to the server has the same rule since 576.

## Checks on the last build

As in `closing-report.md`: full and portable build, encoding guard, `saltests` 801,893, harness 319, hostile suite 837 + 2 x 297 + 8,318, probes 575 / 576 / 577 with 35 / 9 / 6 rows; nothing failed.
