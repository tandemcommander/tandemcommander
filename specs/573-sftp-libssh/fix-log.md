# Fix log - 573-sftp-libssh

Backlog item `sftp-replace-libssh2-with-libssh-and-post-quantum-exchange`. Base: `main` at 37196aa4a (0.8.0 and features 571, 572).

## Before

A server that offers `mlkem768x25519-sha256` only, the test client built from HEAD: `fail handshake -5 The server offers no key exchange method this program supports`.
With `curve25519-sha256` the same server works. The gap is reachable: every connection of the plug-in goes through this exchange.

The archive: `libssh-0.12.2.tar.xz`, SHA-256 49560f67...1c1e9f, its signature good, key 88A2 28D8 9B07 C2C7 7D0C 7809 03D5 DF8C FDD3 E8E7 (named on libssh.org).

## Risk check before `session.cpp` was touched (step 1 of the item's Approach)

The connection layer (`sshlink.cpp`, `sshkey.cpp`) was written first and driven by the test programs alone. Results, Debug, the vendored library with its patches:

| Question | Result |
|---|---|
| hostile server, plain / only ETM-256 / only ETM-512 | 736 of 736 (738 with the two host key rows added later) / 221 of 221 / 221 of 221 |
| no memory at one single place, library and OpenSSL | 4,348 of 4,348, and the counts reach past the end of the whole operation (last refusal at 350 of 450 and 3,440 of 3,900) |
| keys and host keys of `matrix572.py` (paramiko) | 50 of 50 (one row's expectation changed, see below) |
| several sessions in threads, real OpenSSH 9.6 and 10.0, every cipher kind, `RekeyLimit 1M 5s` | `openssh573.py` `threads-*`: 7 of 7, 8 connections at once each |
| login in several steps | `steps-*`: 5 of 5 (key + password, key + questions, password + questions, questions, RSA key + password) |
| the user stops at random moments, on a slow line too | `stop-*`: 360 connections, 317 stopped, no damage, no leak |
| line with 60 ms there and back | `slow-*`: 2 of 2 |
| mlkem768x25519 with OpenSSH 10 | 400 exchanges without a failure (the 1,500 follow at the end) |
| speed, Release, OpenSSH in a local container, 400 MB, six runs each, MB/s | writing 86-97 (libssh2 68-81), reading 200-219, mean 211 (libssh2 212-228, mean 222) |
| speed at 10 ms / 60 ms there and back | writing 51-55 / 16-17 (libssh2 8 / 3), reading 41-42 / 11.5 (libssh2 28 / 10.5-12) |
| size of the patches | eight, 383 lines added, 78 removed; neither the packet code nor the key exchange is rewritten |

Both clients of the speed rows read and write 256 KB at a time, as the plug-in does (`XFER_BUFSIZE`), and wait for the socket as their plug-in does. A first measurement
with 64 KB gave libssh2 32-36 MB/s for reading, because its read-ahead depends on the buffer it gets; that said nothing about the program and is not used. The comparison
that counts for FR-015 is the one of the two plug-ins in the program, see *After*.

**Decision: go on.** Nothing of it needed a deep change of the library.

### What the patches are for, proved by taking each away

The library without one patch, all suites: without 02 21 rows fail and 163 refusals of memory; without 07 7 rows; without 08 140 refusals of memory. Without 01 and 04
`sshlink.cpp` cannot be built. 03, 05 and 06 are no matter of a packet; see `src/common/dep/libssh/readme.txt`. The first run without 02 showed that no row covered
"the renewal brings another host key": `renewal-with-another-host-key` was added and fails without it.

## Attempts that failed, and what they showed

1. **The socket had two owners.** After a read error the library closes it, then the plug-in's code did: another thread's new socket could have been hit. Now the library
   owns it from the first wait on, before that the link does.
2. **"Connection lost" hid the reason.** The library overwrote the first fatal error with the end of the socket: patch 02 keeps the first.
3. **The login with an RSA key raced with the server's list of signatures** (`sign-announced-refused` failed now and then). The service request is part of `Connect`, so
   the list is there before the first key is tried.
4. **A renewal during the login ended the connection** (libssh alone; libssh2 kept it): patch 07, rows `renewal-in-login`, `-in-password-login`, `-in-questions`,
   `-while-user-thinks`. The old client passes all four, so this would have been a regression.
5. **The sweep without memory: 3,048 of 3,158.** Patch 08. When its counts were measured, they ended in the middle of an operation (libssh2's numbers); with the right
   counts one more place was found: the server's first line was lost in silence and the connection waited for the time-out. Its error value -1 is a number of bytes there,
   so without any memory the loop would never have ended.
6. **OpenSSL cannot start without memory** (it crashes in its own start and end). The same in 572 and not ours; the test client starts it before memory is refused.
7. **`ka-upload-drained-slowly`** failed now and then: 128 KB of the client disappear in the buffers of Windows. 9 portions instead of 11.
8. **The probe `openssh573.py`** connected before `sshd` listened (the port of a container is open at once): it waits for the first line of the server now.

## Expectations of the hostile suite that changed with the client, by group

A suite whose expectations move with the code proves something only when each move has its reason.

- **Numbers.** -7, -8, -6 and the like became -13: the link has one number for "the connection is over". The texts `NO_KEX`, `NO_HOST_KEY`, `NO_CIPHER`, `NO_MAC`,
  `NO_COMPRESSION` keep -5 and are still compared word for word in the eleven `none-*` rows, `issue-ctr-list-of-0.7.0` and the `renewal-no-*` rows, two of them inside a login.
  `lists-cut` and `lists-without-end` are a damaged message, not "nothing in common": -13.
- **Texts of libssh2 itself** (`GENERAL`, `NO_SIGNATURE`) are not compared any more; the number is.
- **A cipher with its own tag needs no MAC.** `issue-chacha-list-of-0.7.0` and `renewal-no-mac-chacha` went from "refused" to OK, as OpenSSH does it. The refusal for want of a
  MAC is checked with CTR.
- **The time of a disconnect.** `ka-disconnect`, `no-ka-disconnect` said "timeout shutdown 1900 3000": libssh2 waited for a server that trickles. The link never waits when
  it closes, so the rows say OK, and **every** row fails when closing takes more than 200 ms (`STAGE free fail`). That includes these two with the trickling server.
- **`mkdir-keepalive-silent`** was "late ... -9" and is "timeout mkdir": stricter, the time is checked as well. **`opendir-keepalive-reset`** is gone: it used a hook of
  libssh2 (the first send of a keepalive is refused). A reset in the middle of an operation is in `upload-reset-*` and `sftp-end-*`.
- **`kex-ecdh-compressed`** is OK: RFC 5656 allows a compressed point. The point at infinity and points off the curve are still refused.
- **`length-*-40000`** is "sound": the library takes packets up to 256 KB, as OpenSSH does.
- **`bad-mac-*`, `bad-tag-*`** say the handshake instead of the login: the service request moved into `Connect`, and that is the first encrypted answer.
- **Renewal in the login**: no expectation was loosened. The four new rows pass with both clients.
- `matrix572.py`, `host-rsa-and-ed25519-as-0.8.0`: `hostkey=ssh-rsa` instead of `rsa-sha2-`. The client names the type of the key, which is what the stored trust is about.

New: 42 rows of the post-quantum exchange (every size of the answer, damaged parts, renewals in both directions), 10 rows `stop-*`, two of the host key at a renewal.

## Findings fixed on the way

- The text of an ended connection could be "No error" (what the library says when it recorded nothing): "The connection ended".
- **A cancelled upload opened the Copy dialog again**, one Enter away from starting from the beginning (572 and earlier did it too; seen because the probe answered it). The
  plug-in told the core "the path is wrong"; now it says "ended before it was whole" (`CopyOrMoveFromDiskToFSEx`). Rows `CANCEL-UP-*`, `CANCEL-REPLACE-*`, `TIMEOUT-UP`.
- **Run-Time Check Failure in the Debug build**, two conversions to a smaller type in `sshlink.cpp` and `sshkey.cpp`, found by the probe of 531 (rows KEY, KEYPW). The values
  are masked, and the test client is compiled with `/RTCc` like the plug-in, so that the suites see such a place.

## What the program showed that the link alone did not

1. **After a cancel or a time-out the core went back to the former folder - on the same silent server.** One press cost 31 s, one time-out of 10 s cost 30 s and ended in the
   Configuration window. Now the panel stays in the folder it shows, with the listing it has, and the plug-in asks the server for nothing (`StayInPath`, `RefreshAfterOperation`,
   `ReconnectLostInChangePath`); the next action of the user connects again. Before: `CANCEL-LIST` no end in 40 s, `TIMEOUT-LIST` 20.8 s and two new connections. After: 0.8-0.9 s,
   10.8 s and none.
2. **A limit that stays:** when the line goes silent after the folder was found and during its listing, the old listing is gone already; the panel then goes to a local drive at
   once, also without waiting.
   Another one: after a cancel or a time-out in the middle of a move or a delete the panel still shows what is gone already, until the user's next action or Ctrl+R.
   And a line on which no answer comes within 0.7 s (40 kB/s and below, or 900 ms there and back) still loses its connection at a cancel (FR-008).
3. **The 0.7 s for the server's last answer make no sense while connecting**: nothing could be saved. 1.3-1.4 s became 0.6 s; three rows `stop-*` of the suite expect that now.
4. A silent server keeps the temporary file of a cancelled upload. The user is told its name once, and the plug-in offers to delete it at the next connection (105, 139).
5. **A download was 11 % slower than in 572** (172 against 193 MB/s), though the link alone was as fast (216 against 212-228). `Read` gave each answer of 32 KB by itself, so the
   plug-in wrote 6,400 times to the disk instead of some 800. Now a read goes on for 20 ms to fill the buffer. Reading 64 KB from the socket instead of the library's 4 KB was tried
   first and changed nothing; that patch was thrown away.

### Speed in the program (SC-006), 200 MB, best of 3 (fast) and of 2 (60 ms)

| line | way | 573 | 572 |
|---|---|---|---|
| fast | down | 198.0 MB/s | 202.8 MB/s |
| fast | up | 77.2 | 63.0 |
| 60 ms there and back | down | 15.9 | 16.0 |
| 60 ms there and back | up | 22.8 | 3.9 |

The fast rows are from the final code; the others were measured before the change of `Read`, which does not touch writing, and are repeated in *After*.

- **A row of the hostile suite with an expectation the runner does not know passed silently.** Such a row fails now. Four rows for names of a listing (empty, not UTF-8, too long,
  with a zero) are new.

## What the outside consultants said about the finished diff

Codex read the whole diff (13 findings). Each was checked in the code; what is not listed as corrected stays as it is, for the reason given.

| # | finding | decision |
|---|---|---|
| 1 | empty channel data, CHANNEL_SUCCESS and the like put the time-out off for ever | **corrected** in patch 01: only data for SFTP and the steps of a key exchange count; other messages 32 times at most. Rows `busy-*` |
| 2 | a refresh at a silent server costs two time-outs | **corrected**: it connects again as before (the core leaves the file system when a refresh fails), but a server that still says nothing gets 1.5 s for the connection and for the handshake. Row `TIMEOUT-REFRESH`: one message after 11.8 s with a time-out of 10 s |
| 3 | at 600 ms there and back the cleaning up after a cancel takes up to 1.9 s | each request of it has 0.7 s, so that the connection stays and no temporary file is left (FR-008); **since the review** all of it together has 2 s at most (`CANCEL_ALL`) |
| 4 | requests nobody waits for can pile up at a server that never answers them | **corrected**: above 4,096 the connection ends |
| 5 | a server that says "end of file" too early: the short copy replaces a whole local file without a word | **corrected**, see below. It was so before this feature, but no specification wanted it (severity 4) |
| 6 | a target that appears after it was looked for | decided in 139 (`impl-notes.md`, D3 and R2): what is then there is protected by the plain rename, which version 3 of SFTP forbids to replace, and by the exclusive create; only a server without an exclusive create gets a plain one, else it could take no new file. A client cannot close the gap at a server that breaks the protocol |
| 7 | a local file is written in place where no temporary file can be made beside it | decided in 139 (`impl-notes.md`, D6; `spec.md`, FR-002), with a line in the log |
| 8 | the listing of a stopped read is shown as the folder | decided in 133; the backlog item `sftp-listing-end-ambiguities` has it |
| 9 | the name to focus is not cleared when the panel stays where it is | **corrected** (`StayInPath`) |
| 12 | the hash of the passphrase stays on the stack in `bcrypt_pbkdf` | **corrected**, patch 09 |
| 10 | extra bytes after a USERAUTH_SUCCESS are not refused | unchanged: the message is authenticated and has no content, nothing reads the bytes |
| 11 | a server can send the password back in its farewell text, which the log shows | unchanged: the server knows the password anyway, and the log is a window of the user, not a file |
| 13 | a server that says a version of SFTP above 3 is accepted | unchanged, as in 572: the client asked for 3; an answer that is not of version 3 ends the connection |

Agy read the diff while these corrections were written. It found 2, 8 and 9 again, and:

| finding | decision |
|---|---|
| the sources of libssh differ from patch 01 | not so: `import_libssh.py --check` compares 128 files, 0 differences (it read the patch before it was written again) |
| after every connection the library has "Invalid argument" noted as its error; a later failure without a text would show it | **corrected** (`ssh_reset_error` in `CSshLink::Connect`) |
| at a renewal waiting messages are sent with the new keys before the host key is compared | unchanged: only who holds the keys of the running connection can take part in a renewal |

Five rows of older probes fail on this branch: P1, P5, P5M and QRLONG of 133, DROPDIR2 of 258. **The same five fail on the plug-in of 572** (built from `main`, put into the same
program), with the same facts: they expect limits of path lengths and a refusal that features after them changed. Nothing of it comes from the library; the rows are left as they are.
All other rows of the old probes pass: 133 72, 217 18, 220 6 + 4, 258 19, 531 39.

**Finding 5 in detail.** The size was compared for a move only (138). Now `DownloadOneFileImpl` counts what has come; when it is less than the listing said, the server is asked
for the size once more (`SftpDownloadWhole`, 9 checks of the harness), and when that is more too, the download has failed: "the file on the server could not be confirmed complete".
The old local file stays. Where there was none, what has come is kept and the same is said: every file of `/sys` says 4,096 bytes and has fewer, and such a copy worked before. Rows
`SHORT-NEW` and `SHORT-REPLACE` of the probe do it with a file of `/sys` at a real server. Limit: to replace an older copy of such a file, delete it first.

## After (the code with every correction above)

| check | result |
|---|---|
| `hostile_packets_server.py`, three runs | 772 of 772, 232 of 232, 232 of 232 |
| the same, every allocation refused once (`memory`) | 4,348 of 4,348 |
| unit harness | 300 passed |
| `matrix572.py` (watched by `library573.py`) | 50 of 50; no file but the key file, no variable, no registry key |
| `library572.py` | all |
| `openssh573.py` | 18 of 18; 1,504 key exchanges with `mlkem768x25519-sha256`, 0 failed |
| `openssh564.py` | 101 of 101 |
| `sftp573_probe.ps1` | 40 rows, all; cancel 0.2-1.3 s, time-out of 10 s: 10.1-11.7 s, one message |
| `sftp572_probe.ps1` | 8 of 8: a server trusted by 0.8.0 is not asked about; unloaded, loaded again; keys; no leak |
| older probes | see above |
| `import_libssh.py --check` | 128 files, 0 differences |

**Speed (FR-015, SC-006)**, this plug-in and that of 572 in the same program, by turns, 200 MB, one round on the code after the first review (the round before it, best of 2: 156.0 / 156.1, 61.3 / 57.8, 15.9 / 16.0, 22.8 / 3.9):

| line | way | 573 | 572 |
|---|---|---|---|
| fast | down | 186.6 MB/s | 173.0 MB/s |
| fast | up | 76.5 | 52.0 |
| 60 ms there and back | down | 15.8 | 16.0 |
| 60 ms there and back | up | 22.6 | 3.8 |

The speed of the machine differs between the measurements for both programs; only the comparison counts.

## Review

### Round 1: two MUST, two SHOULD, three NOTE - all corrected

No loss of data, crash, leak or wrong acceptance was found; the decisions of the maintainer are followed.

| finding | what was done | before | after |
|---|---|---|---|
| **M1** a cancelled upload on a line of 60-200 kB/s ended a connection that worked and left the temporary file: `Write` did not ask for the stop between its requests, and 0.7 s did not do for what was on its way | `Write` stops between two requests (it says how much it took); a server that goes on answering has up to 1.3 s; a transfer starts with 2 requests on their way, not 4 | 17 of 24 stops ended the connection (measured by the second review: 50-200 kB/s, both ways, three moments each); the probe had no row that looked | none of 24;  `CANCEL-*-RATE-200/120/60`: 0.25-0.85 s, no message, no new connection, no `.tcpart` |
| **M2** a Diffie-Hellman group was asked for with 2,048 bits, 572 asked for 4,096 | patch 10-group; the server of the suite checks the numbers it is asked for | 3 rows `*gex` fail | pass |
| S1 `README.md` promised more of ML-KEM than it gives | it says what is protected and that the login is not changed | | |
| S2 the text behind a zero in a question of the server is not shown any more: the library ends it there | recorded, no change: a server that asks so hides only its own words (severity 2). The dead code for it is gone | | |
| N1, N3 two old words in `readme.txt` and `architecture/10` | corrected | | |
| N2 a cancelled move or delete leaves names in the panel | recorded above under the limits | | |

One row of the suite had to change with it: `ka-upload-drained-slowly` holds the line at the 15th request, because two requests fit whole into the buffers of Windows.

### The consultants on these corrections

Both were asked about the small diff alone: does the cleaning end, can a short write be taken for a success, is anything else weaker than in 572.

| finding | by | decision |
|---|---|---|
| after the cancel one more piece was written, when it came while `Write` waited | both | **corrected**: asked after each answer. `CANCEL-UP-RATE-60` went from 1.25 to 0.73 s |
| a read that has data asks for more after the cancel | both | **corrected** |
| each request of the cleaning has its own 0.7 s, together 2.7 s | both | **corrected**: 2 s for all of it (`CANCEL_ALL`). Row `stop-many-requests` |
| the view of a file (F3) closes it after its wait window is gone, so a cancel did not reach a server that said nothing to the close | agy | **corrected** (`ViewFile`): closed while the window is there. Read in the code, no row: the moment cannot be hit from outside |
| the signature of the server may be made with any method of the client's list, not only with the one agreed on | both | **corrected**, patch 11-signature. Never SHA-1, so nothing could be forged; 572 refused it. Rows `hostkey-rsa-*`: 3 accepted before, refused now |
| a public value of Diffie-Hellman with fewer than four bits set is taken | codex | unchanged: such a value tells the secret only to the server that sent it and knows it anyway; someone in between cannot send it, the host key signs it. 1 and p-1 are refused |
| the generator p-1 passes the check of the library | agy | unchanged: OpenSSL refuses the secret that follows, the connection ends |
| RSA host keys from 1,024 bits | agy | unchanged: 572 named no smallest size either |
| a short write taken for a success | both | not possible: a file is whole only when all its bytes were sent and the close was confirmed |

### Round 2: no MUST, two SHOULD, five NOTE of severity 2-3

The corrections of round 1 were measured again with the code before and after them, also with a stop that comes and goes at random during 6 MB each way: the content was identical.

| finding | what was done |
|---|---|
| S1 the rows `stop-slow-*-keeps` passed by luck with the code before | each runs at 400, 550, 700 and 1,000 ms; an upload failed at the first three before, a download at all four |
| S2 a cancel before the question "overwrite it?" and an answer after more than 2 s: the next request ended a healthy connection, an empty `.tcpart-*` stayed | the cancel is looked at after the question, in both directions, before the server is asked for anything |
| N1 a cancel in the last moment of a successful login stayed noted and ended a later request | the connection is closed and the login counts as cancelled |
| N2, N3 two comments that were not true any more (`openssl/readme.txt`, the limits in `sshkey.cpp`) | corrected; the limits stay those of 572 |
| N4 the delete of left temporary files had no wait window to cancel it | it has one |
| N5 very slow lines still lose the connection at a cancel | recorded above under the limits |

## Analysis of spec, plan and tasks

First run: 1 HIGH (FR-015 and SC-006 gave two measures of "not slower"), 1 MEDIUM, 1 LOW, all corrected in `spec.md`. Second run: nothing left; every requirement has a task.
