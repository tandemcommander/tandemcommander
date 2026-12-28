# Fix log - 564-sftp-etm-macs

Backlog item `sftp-cannot-connect-to-a-server-that-offers-only-etm-macs` (GitHub issue #46). The item has no maintainer decisions.

## Before (main at bf01a7fff)

| Measured | Result |
|---|---|
| OpenSSH 9.6p1 with exactly the MACs of the issue, client = `hostile_packets.c` on the vendored libssh2 | refused with AES-CTR, with chacha20-poly1305 (sshd itself needs no common MAC there, libssh2 does) and with both; with `hmac-sha2-256` added all three connect |
| the plug-in in the program (portable build of main) on the same server | *SSH handshake failed: Unable to exchange encryption keys* with both ciphers |
| `run_hostile_packets.cmd` | 222 of 222, none of them with ETM |
| the new rows with the old lists and library | 306 of 423 pass |
| the new rows and lists with the library of main | 407 of 432: messages (13), refused renewals (7), `disconnect-in-operation` (1), `no-memory-for-mac-*` (4) fail |

So ETM itself needed only the two names: feature 538 had corrected the code. The rest is the message and three defects next to it.

## What was done

- `src/plugins/sftp/sshalgs.h`: the lists, one place for the plug-in and its test client. The ETM MACs come last.
- libssh2 (`readme.txt`, feature 564): the reason of a failed negotiation in fixed texts; a failed key exchange ends the session and keeps its reason.
- Test server: negotiates like a real one, hmac-sha2-512 and ETM, AES of 128 / 192 bits, strict key exchange, verifies every MAC of the client; `--macs`.

## Findings fixed on the way (severity 5 or less)

1. **A packet whose MAC could not be computed was compared with zeros** (`fullpacket()`): without memory for the hash a forged packet with a zero MAC was accepted. Rows `no-memory-for-mac-*`: 4 of 4 accepted before, refused now.
2. **A refused renewal of the keys was not reported** (`_libssh2_packet_add()` returned only EAGAIN): the operation waited for its time-out (4 s in the test, 30 s and more in the plug-in). Now it ends in 0-110 ms with the reason.
3. **The SFTP structure (416 bytes) was never freed when the server had ended the connection** (`_libssh2_channel_free()`). Row `disconnect-in-operation`.

## After

| Check | Result |
|---|---|
| `run_hostile_packets.cmd` | 436 of 436 |
| the same with a server that offers only `hmac-sha2-256-etm`, only `hmac-sha2-512-etm`, only `hmac-sha2-512` | 222 of 222 each |
| the client optimised and without assert (`_CL_=-O2 -DNDEBUG`) | 436 of 436; before the review also ETM-256 only 222 of 222 |
| negative control: library before feature 538, today's rows and lists | 214 of the 432 rows of that moment, 38 crashes |
| `run_hostile_open.cmd`, `run_keyauth.cmd`, `build_and_run.cmd` | 8 of 8, 7 of 7, 281 of 281 |
| `probe/openssh564.py --mb 50`, OpenSSH 9.6p1 | 57 of 57: 48 transfers with 45-91 renewals each, 4 comparisons with the list of 0.7.0, 5 messages (`probe/openssh564_result.txt`) |
| `probe/sftp564_probe.ps1`, the program (portable Debug, hidden desktop) | connect, Copy down and up of 6 MB with AES-CTR and chacha20, 16-19 key exchanges, the message: 9 PASS; the build before (`-Expect before`): 2 PASS |
| `check_encoding.py --strict`, `build.cmd` | TOTAL: 0, BUILD SUCCEEDED |
| `saltests` | 794,598 checks, 0 failed |
| `sftp.vcxproj` Release x64 and `translator.vcxproj` Release Win32, from scratch, own folder | built |

## Consultations (design, 2026-12-28)

Both read the plan. Held and taken over: the reason would be overwritten by the upper layers ("transport read"), so it is kept by a flag (both); a failed renewal is
the end of the session (codex); a server that echoes our markers `kex-strict-c-v00` must not count as a common key exchange (both; row `none-kex-but-our-marker`);
the MAC of a sent packet that cannot be computed (both; rows `no-memory-for-own-mac-*`, passed before too); the test server must check the client's MACs (codex).
Not taken: a server that chooses by its own order instead of the client's (agy) - it breaks the protocol, and it would fail today with other lists too.

## Review

Round 1, an independent agent (branch at bf82dd298): **no MUST**. It repeated the suites, the OpenSSH probe (20 MB) and the probe in the program, put main's version of each library file back
one at a time (4, 9, 5 and 19 rows failed, each only those of that change) and wrote 20 rows for refused renewals and 144 rows with a flipped bit: no crash, no damaged heap.

| Finding | Done |
|---|---|
| SHOULD: a renewal refused during a login with a key is reported as a refused key | `IsKeyExchangeFailure()` in `session.cpp`: a lost connection, no question for a password; the same for a password. Rows `renewal-no-mac-in-login`, `-in-password-login` |
| NOTE: a comment in `Disconnect()`, two file names in plan / tasks | corrected |
| NOTE: a server that closes the connection in the middle of a renewal gives *Unable to exchange encryption keys* | kept: it is what happened |
| NOTE: a MAC that cannot be computed leaves the socket state | the connection is marked dead |

`codex` on the diff (its first answer was empty, my prompt had forbidden it the shell it reads files with):

| Finding | Judged |
|---|---|
| the two early exits of `_libssh2_kex_exchange()` keep the session alive | held: `kex_failed()` is the one end of a failed exchange. Row `renewal-closed` |
| a layer above can replace the code (-7), then the listing shows a number instead of the reason | held (seen as -7 in the close after a refused upload): `_libssh2_error_flags()` returns the code of the reason |
| `_libssh2_wait_socket()` clears the code of a final error | held, corrected |
| the login (as above), the MAC (as above) | the same as the review |
| open SFTP handles are not freed on a dead connection | known before, named in the comment of `Disconnect()`; not touched - some bytes for a lost transfer, and freeing them could touch a handle the plug-in still holds |

`agy` ended at its limit of 9 minutes without an answer.

