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

## Analysis of spec, plan and tasks

First run: 1 HIGH (FR-015 and SC-006 gave two measures of "not slower"), 1 MEDIUM, 1 LOW, all corrected in `spec.md`. Second run: nothing left; every requirement has a task.
