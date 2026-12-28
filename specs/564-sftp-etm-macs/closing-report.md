# Closing report - 564-sftp-etm-macs

Backlog item: sftp-cannot-connect-to-a-server-that-offers-only-etm-macs - GitHub issue #46
Outcome: closed

## What changed

- **Algorithms** (`src/plugins/sftp/sshalgs.h`, `session.cpp`): `hmac-sha2-256-etm@openssh.com` and `hmac-sha2-512-etm@openssh.com` are offered behind the two ordinary MACs. The test client uses the same lists.
- **Message** (`src/common/dep/libssh2/src/kex.c`): a failed negotiation says which kind has nothing in common: key exchange method, host key type, cipher, MAC, compression. English, as the other texts of the library.
- **Library, found on the way** (`kex.c`, `misc.c`, `session.c`, `packet.c`, `transport.c`, `channel.c`, `libssh2_priv.h`; `readme.txt` describes it): see *Findings fixed on the way*.
- **Login** (`session.cpp`, `sftputils.cpp`): a renewal of the keys that fails during the login is a lost connection, not a refused key or password.
- Tests: `hostile_packets_server.py`, `hostile_packets.c`, `run_hostile_packets.cmd` (ETM rows, a server with only the MACs named), `harness.cpp`; probes `probe/openssh564.py`, `probe/sftp564_probe.ps1`.
- `CHANGELOG.md`: two entries. `README.md` and `PRIVACY.md`: read, no change needed.

## Measurements (before / after, commands)

| | before | after |
|---|---|---|
| OpenSSH 9.6p1 with the MACs of the issue, `aes256-ctr`, `chacha20-poly1305`, both | refused | connected |
| `run_hostile_packets.cmd` with the new rows | 306 of 423 | 454 of 454 |
| the same with a server that offers one ETM MAC only | - | 222 of 222 with each |
| the program itself, `sftp564_probe.ps1` | *Unable to exchange encryption keys* | connect, download and upload with both ciphers, 9 of 9 |

## Checks (encoding guard, build, saltests, probes - with numbers)

- Encoding guard TOTAL: 0; `build.cmd` and `build.cmd portable` (Debug) BUILD SUCCEEDED; `sftp.vcxproj` Release x64 and `translator.vcxproj` Release Win32 from scratch built in a folder of their own; `saltests` 794,598 checks, 0 failed.
- `openssh564.py`: 57 of 57 with OpenSSH 9.6p1 (50 MB) and with 9.9p2 (20 MB): uploads and downloads compared by hash while the keys are renewed, a server with ordinary MACs agrees on the same algorithms as 0.7.0, the messages.
- `build_and_run.cmd` 281, `run_keyauth.cmd` 7 of 7, `run_hostile_open.cmd` 8 of 8; the suite also with an optimised client, 454 of 454.
- Not made: a full Release build of the program.

## Reviews (findings and what was done)

Two rounds by independent reviewers, no MUST in either; one SHOULD in each (login, crash at the goodbye message), both corrected with rows of their own. `codex` read the design and the diff: of its two MUST and three SHOULD
all held and were corrected, its NOTE (open handles on a dead connection) is an older limit. `agy` answered on the design; on the diff it reached its time limit. Tables in `fix-log.md`, *Review*.

## Owed to a person (the lines added to the release checklist)

Answer and close GitHub issue #46 (draft in `reply.md`). No line for the release checklist.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- A refused renewal of the keys waited for the operation time-out; it ends at once with its reason.
- A packet whose MAC could not be computed was compared with zeros; it is refused and the connection ends.
- The SFTP structure was never freed after the server had ended the connection.
- After a renewal that failed halfway (memory refused) the goodbye message crashed.

## Limits

- No `umac` MACs, no AES-GCM, no Ed25519 / Curve25519: the Windows cryptography backend of the library has none of them.
- SFTP handles open at the moment a connection dies are not freed (some bytes, as before).
- When a server closes the connection in the middle of a renewal, the message is the general *Unable to exchange encryption keys*.

## New Inbox items (slug - title)

None.
