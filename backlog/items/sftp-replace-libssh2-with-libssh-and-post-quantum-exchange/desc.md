---
title: SFTP: replace libssh2 with libssh, with the post-quantum key exchange
type: improvement
status: in-progress
severity: 6
area: sftp
source: manual
who: agent
created: 2027-01-01
updated: 2027-01-01
verified: 2027-01-01 37196aa4a
effort: L
feature: 573
related: [sftp-session-leak-after-partial-send-or-disconnect, sftp-key-exchange-soak-1500-connections]
depends-on: []
reason: -
---

# SFTP: replace libssh2 with libssh, with the post-quantum key exchange

## Problem

The SFTP plug-in stands on libssh2. Its newest release, 1.11.1, is of October 2024; the fixes made since then exist only in its
development version, and we choose and carry them over by hand. Feature 538 alone ported 90 of them, and feature 572 had to rewrite the
library's OpenSSL part, which nobody else in the world uses or checks. Every further fix is work of ours and a chance to miss one.

libssh (https://www.libssh.org, another project in spite of the name) makes regular releases with security fixes and already has what we
still miss: the post-quantum key exchange `mlkem768x25519-sha256`. Somebody who records an SFTP connection today could otherwise decrypt
it once large quantum computers exist. When the plug-in was made (feature 008) libssh was rejected only because it needs OpenSSL or a
similar library; since feature 572 OpenSSL is there.

## Evidence

Trial of 2027-01-01 with libssh 0.12.2 (2026-07-28), outside the repository: attachments `libssh_trial_result.md` (all numbers, how
measured, what was not) and `libssh_trial_client.c`.

| Question | Result |
|---|---|
| Build | 71 C files, no change in its sources, Visual Studio 2022, static, with the OpenSSL of feature 572; two generated headers to store, two one-line headers to add |
| Licence | LGPL 2.1, a few files BSD, ISC and public domain; fits GPLv3 or later |
| Size | release test program +100 KB against libssh2 |
| Keys, servers and ciphers (the matrix of 572 as it was then) | 31 of 32; the failure: an RSA key at a server that sends no `server-sig-algs` |
| Hostile server (630 of 685 rows usable) | 581 as expected, no crash, no memory damage; 3 rows leak, 2 hang (absurd number of bcrypt rounds), 22 end only by the time-out |
| `mlkem768x25519-sha256` | works against a Python server; damaged answers refused |
| OpenSSH 9.6, Ed25519 key, 200 MB | as fast as libssh2 |
| SHA-1 signature | never made |

What libssh does differently and the plug-in must not take over:

- **`sftp_rename` replaces an existing file without a word** when the server has `posix-rename@openssh.com`. The plug-in's
  `Rename(..., replace = FALSE)` relies on the opposite: the user would lose a file.
- No keepalive call in a client build; time-outs count per message and add up (error after 28.2 s with a limit of 4 s in an upload).
- It owns and closes our socket; no hook for our wiping allocator; it reads `known_hosts` and its configuration unless told not to.

**Cancel, also today.** `CSFTPSession::RequestCancel` (`src/plugins/sftp/session.cpp`, about line 795) says `shutdown()` wakes a waiting
call. In the test client it did not, with libssh2 as well: cancelled after 1 s, returned after the whole limit of 4 s. In the program that
would be up to the operation time-out (30 s by default). Not measured in the program.

Since the trial, feature 572 (closed at 026cb28dd) has grown its matrix to 50 rows and its hostile suite to 689, with 222 more for each ETM MAC.

Plug-in side: 42 functions of libssh2, 69 lines of `session.cpp`; also `session.h`, `sshalgs.h`, `sftputils.*`, the transfer loops of `operats.cpp`.

## Expected

- The SFTP plug-in uses libssh, newest release, linked statically; libssh2 is gone from the sources, notices, SBOM and version checks.
- Everything that works after feature 572 still works: every row of its key and algorithm matrix (also RSA without `server-sig-algs`), all
  logins (password, keyboard-interactive, key, several steps), the trusted servers stored by 0.8.0 without a changed-key warning.
- `mlkem768x25519-sha256` is agreed with a server that has it; with others the exchange is as before.
  1,500 key exchanges in a row with a real OpenSSH server (9.9 or newer) do not fail once: a lost leading zero shows about once in 256.
  A malformed, short or wrong answer ends the connection with a message, also when the keys are renewed during a transfer.
- **A rename never replaces an existing file unless the user agreed**, with and without `posix-rename` on the server.
- Cancel takes effect within about a second in connecting, listing and transfers, measured in the program.
- A server that stops answering ends an operation after the time-out set by the user, not after several of them.
- The server side of the hostile suite runs against the new client: no crash, hang, leak or wrong acceptance, in all its MAC and GCM modes.
- An encrypted key file cannot hold the login for minutes or hours: the limits that 572 set inside libssh2 hold with libssh too.
- No SHA-1 signature; the weak algorithms not offered today stay out; no `known_hosts`, configuration file or environment is read.
- Several sessions at once, a slow line and the unload of the plug-in are tested; no leak in Debug; transfers are not slower than with 572.
- `PRIVACY.md` names the new identification of the program to servers; `CHANGELOG.md` and `README.md` name the post-quantum exchange
  without promising more than it gives.

## Decisions

- The SFTP plug-in changes from libssh2 to libssh - libssh2 makes hardly any releases and we do not want to keep rewriting it (2027-01-01)
- The post-quantum key exchange is part of this change and replaces the separate item (2027-01-01)
- It is done right after the SFTP plug-in with OpenSSL is finished (2027-01-01)

## Approach

1. **First what the trial did not measure**, before the port: several sessions in threads, a login in several steps, a slow line, memory
   refusals and MAC failures. If something there cannot be solved by a small patch, stop and report; libssh2 with 572 then stays.
2. Vendor the release with its SHA-256 and checked signature, the two stored headers and a `readme.txt` as for the other libraries. Write
   `config.h` by hand: the one CMake makes on Windows has wrong paths (C4129).
3. Keep our patches few and each in its own named place; about five are known: rename without replacing, RSA with SHA-2 when nothing is
   announced, keepalive, a wait that can be cancelled and is limited as a whole, the leak in `sftp_open`.
4. `CSFTPSession` keeps its interface; the change stays inside `session.cpp` / `session.h` where possible.
5. The limits of the cost of an encrypted key file (PBKDF2, scrypt and bcrypt rounds) are in files that go (`openssl.c`, `pem.c`): move them to
   `keyload.cpp`, before the key goes to the library, with the rows of 572 (`pbkdf2-endless-*`, `bcrypt-endless`).
6. Take out libssh2 last, when every check passes, in a commit of its own.

## Notes

- Replaces the item `sftp-post-quantum-key-exchange`.
- Stays from 572: the OpenSSL project, the key rules and texts, the host key order, `probe/matrix572.py`, `hostile_packets_server.py`, `sftp572_probe.ps1`, `library572.py`.
  What the consultants and reviewers found: `specs/572-sftp-openssl/research.md` sections 6 and 7 and `fix-log.md`. Goes:
  `openssl.c` of libssh2 and all patches of libssh2, the client side of the hostile suite.
- The two related items describe faults of libssh2; look at the end whether they still exist.
- libssh is not free of faults: 26 CVEs in two years, about ten concern a client; until 0.12.1 AES-GCM with OpenSSL did not really check
  the integrity (CVE-2026-59847). Hence the full test round and the newest release only.
- The post-quantum exchange protects recorded connections, not the login: host and user keys stay classic signatures.
- Severity 6: no function is missing for most users; the risk is the upkeep of security code.

## Log

- 2027-01-01 — created (source manual)
- 2027-01-01 — maintainer decisions of 2027-01-01 recorded
- 2027-01-01 — attached libssh_trial_result.md (10.6 KB)
- 2027-01-01 — attached libssh_trial_client.c (16.9 KB)
- 2027-01-01 — moved to Next position 1
- 2027-01-01 — verified at 37196aa4a: at 37196aa4a: libssh2 1.11.1 is the library; a server that offers only mlkem768x25519-sha256 is refused (hostile_packets client: fail handshake -5)
- 2027-01-01 — run started, feature 573
