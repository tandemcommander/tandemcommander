# Fix log - feature 576

Backlog item `sftp-healthy-slow-upload-given-up-and-last-gaps-of-575`. HEAD at the start: 42027dc64.

## Measured before the change (2027-01-02)

All six sites stand in the code as the item says. Points 1 and 2 driven with the new rows of the hostile suite against the unchanged link, time-out 1 s:

| Row | Result |
|---|---|
| `upload-after-download` (200 kB/s, 1,000,000 bytes) | time-out after 4.2 s (*Crumbs*) |
| `upload-after-download-4k` (4 kB/s, 36,000 bytes) | time-out after 1.1 s (*Deadline*) |
| `slow-answer-4k`, `slow-answer-4k-ctr` (one answer of 32,000 bytes) | time-out after 4.0 s |
| `slow-listing-answer-4k` (one answer with 100 names, 31 kB) | time-out after 4.1 s |
| `crumbs-nothing-in-parts`, `-mkdir` (empty messages of 3,000 bytes in parts) | end after 4.0 s, as they should |

`SIO_TCP_INFO` on loopback: `BytesOut - BytesInFlight` follows a receiver of 4 kB/s in steps of 1-4 kB while `send()` is silent.

## The plan and the consultants

Both (agy, codex) answered the question about points 1 and 2. Taken over: confirmed writes must not count twice; the number of the request is read first; rubbish behind
the declared data does not count; bytes of an unfinished message are only looked at, never booked and taken back (the debt fell on another file, and an unsigned
number turned over); data sent again are taken off; an answer that is here in part is not waited for; a server that takes and confirms nothing (one write
counts, not fifty-six). Not taken over: small writes whose size follows the speed (research 1, *Alternatives*).

## Points 1 and 2 (the link)

| Row (time-out 1 s) | before | after |
|---|---|---|
| `upload-after-download`, `-4k` | time-out after 4.2 s / 1.1 s | whole |
| `slow-answer-4k`, `-ctr`, `slow-listing-answer-4k` | time-out after 4.0 s | whole |
| `crumbs-nothing-in-parts` / `-mkdir` | 4.0 s | ends after 6.1 s (one unfinished message is waited for) / 4.0 s |
| `crumbs-rubbish-behind-data` (1 byte of data and 3,000 of rubbish) | 5.5 s | ends after 5.3 s |
| `crumbs-taken-not-confirmed` (takes 40 kB/s, confirms nothing) | 1.1 s (*Deadline*) | ends after about 8 s |
| `crumbs-write` | 4.0 s | ends after 8.0 s: the 50,000 bytes of its first window are taken, that pays for one period. The row expects 7-10 s now |

**A regression of the first version, found by the suite**: `busy-global-request-*` did not end. Each answer to an empty question of the server was taken by it, and that
counted as a sign of life. Now only bytes in front of the end of the channel's own data do.

### What Windows says of a line that loses packets and of one that is cut (Windows -> WSL, packets of one port dropped)

| Time | Sent | On the way | Sent again | taken = sent - on the way - sent again |
|---|---|---|---|---|
| 0.4 s (real losses) | 49,520 | 20,320 | 14,600 | 14,600 |
| 1.2 s | 80,296 | 4,380 | 42,424 | 33,492 |
| 1.6 s, the line is cut | 90,162 | 4,380 | 46,804 | 38,978 |
| 11.0 s, five repetitions later | 97,462 | 4,380 | 54,104 | 38,978 |

So data sent again are in "sent" and have to be taken off (the first plan did not and would have taken each repetition for a sign of life); a cut line stands still, and the wait
ends after the time-out as before.

## Points 3 to 6 (the operations): `probe/sftp576_probe.ps1`

| Row | Program before | After |
|---|---|---|
| RESUME-OTHER-3 [5] | **joined from two files** | the whole file through one open file |
| RESUME-OTHER-2 [5] (exchange while the question waits) | nothing joined, told | the same |
| DELETE-IN-LISTING [3] | **the file of the other folder deleted** | untouched, told |
| CHMOD-IN-LISTING [3] | **the file of the other folder changed**, nothing told | untouched, told |
| UP-OTHER-SAME-DATE [4] | **the other local file deleted** | it stays, told |
| PARTIAL-STAYS [6] | the seam is not known there; read in the code | stays, *Cannot delete "<full path>"* |
| RESUME-PLAIN, UP-PLAIN, PARTIAL-GONE | PASS | PASS |

*Change Owner* has the same lines as *Change Permissions*; its command is in a menu of the plug-in that the hidden desktop does not drive: read, NOT DRIVEN.

Probe of 575: 28 of 29 rows PASS at once. RESUME-CUT cut the file at the second close, and there is none any more before the reading; it cuts at the first close now.

## The consultants on the finished change (agy, codex), and the second version of the link

Each claim was checked in the code. The guide for what to do with it: a healthy slow line comes before a server that only wastes time - that one harms nobody, *Cancel* ends it at once.
So the accounting by single writes was replaced by a simpler rule: **what the server has taken counts at once, up to four writes since its last answer to a write; a confirmed write
counts when its answer comes, in whatever order.**

| Claim | Found | Done |
|---|---|---|
| a write that is still being sent is not in the queue of its file, so what is taken of it does not count | true: row `upload-small-window-4k` (room for 1,000 bytes four times a second) ended after 4.0 s | repaired by the new rule; the row passes |
| confirmations out of order count only behind the first one | true in the code; the new row `upload-first-confirmed-last` passed before too (what was taken paid for it) | repaired by the new rule |
| the overhead of 56 packets is taken off at once, so the place stands still for seconds on a line of 2 kB/s | true | a sign of life is now every byte in front of the end of the channel's data, overhead or not |
| a listing with one name and 200 kB of rubbish behind it counts whole | true: row `crumbs-rubbish-behind-name` did not end in 12 s | counts at most 4 kB for each name; ends after 8.1 s |
| half an answer in the channel lets 56 writes count | true | gone with the old rule |
| a padded refusal of a write counts 4 kB | true | an answer to a write counts the data of the write, and only when it is OK |
| an answer nobody waits for any more counts | true, and **kept**: a healthy slow line that answers out of order would be given up; there are at most as many as were asked for | limit |
| without `SIO_TCP_INFO` the rule of 575 stays | true; the program needs Windows 11, which has it | limit |
| the question after the listing is left out for an empty folder, but its date is set afterwards, through a link | true | asked directly before the date is set |
| the temporary file of a replaced local file is removed by its name alone | true | its identity is compared; where the disk tells none the name decides (random, used by nobody else) |
| "Cannot delete" when the folder of the partial file is gone | true | `ERROR_PATH_NOT_FOUND` is silent too |
| a *parent* folder exchanged for a link; a file exchanged between the comparison and its removal; a file on the server with another beginning and the same last 4 kB | true | limits: SFTP has no handle of a folder, the removal goes by the name, the comparison of *Resume* is that of 575 |

Two own mistakes on the way, both found by the rows: bytes of the packets instead of their data counted (`crumbs-write` did not end: 20 bytes of data make 80 on the line), and the small
requests of a download counted (`crumbs-rubbish-behind-data`). Now only data, and only while a write is not answered.

## Review

**First review** (independent agent, refute-first; own rows, its tests 200 rows of the suite): one MUST, three NOTE, nothing in points 3-6.

- MUST: a healthy slow upload was still given up when the server renews the keys in the middle of it. While the library holds a write, the end of the data was noted in front of it and not moved when
  Windows took the write, because nothing followed. Repaired (the end moves once more, `Held`); row `upload-slow-new-keys`: time-out after 7.3 s -> whole.
- NOTE: FR-001 and SC-002 of the spec said what the first version did: corrected.
- NOTE: the fast upload of one big file 7 % slower: measured again on the last build, see *Speed*.

**Second review** (22 own rows with renewals of the keys at every place, also with other send buffers; `operats.cpp` read again): no MUST, no SHOULD, three NOTE of severity 1-3, kept as limits:

- during a renewal of the keys the server confirms nothing until our answer arrives behind everything that was sent before it: more than 128,000 bytes in front of it on a line that has become slow
  end with the time-out (shown with a send buffer of 400,000 bytes, not with that of Windows);
- after a loss with a time-out of TCP the place may have jumped ahead by what was on its way; until the real one has caught up only the answers tell that the line works (no worse than before);
- the last bytes the library holds can be up to about 3 kB behind the noted end when nothing follows them.

## Checks on the last build

| Check | Result |
|---|---|
| `check_encoding.py --strict`; `build.cmd full`, `build.cmd portable` | `TOTAL: 0`; succeeded (`src/common`, `src/vcxproj` unchanged: no `translator.vcxproj`) |
| `saltests`; harness of the plug-in | 801,893 checks, 0 failed; 307 of 307 |
| hostile suite | 830, 290, 290, 8,318: every row passes |
| probes 573 / 574 / 575 / 576 | 40 / 20 / 35 / 9 rows PASS |

- Two probes at the same time in one folder of the program fought for its settings file (three rows failed): each has a copy of its own now.
- RATE-down of 574 was 18 % off while the suite and another probe ran; alone it passes.
- CANCEL-DOWN-STALL of 573 failed twice: the 200 MB were here whole before the line was stopped. The row slows the line first now; 3 of 3 pass.

## Speed (this program / the one before, ms, at most 10 % more)

Last build, best of 6: fast-huge-up 2,515 / 2,456, fast-huge-down 1,187 / 1,158, fast-many-up 1,143 / 1,143, fast-many-down 1,000 / 1,009. First version of the link, best of 2: slow-huge-down 12,716 / 12,616,
slow-huge-up 8,842 / 8,839, slow-many-down 122,655 / 122,659; slow-many-up one round, 153,783 / 155,551 (the run reached its time limit). The 7 % of fast-huge-up in that run (best of 2) did not repeat.
