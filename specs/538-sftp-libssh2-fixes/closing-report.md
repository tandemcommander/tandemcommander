# Closing report - 538-sftp-libssh2-fixes
Backlog item: sftp-libssh2-security-fixes-made-after-1-11-1 - SFTP: libssh2 security fixes after 1.11.1; a hostile server crashes or over-reads
Outcome: closed

## What changed

- `src/common/dep/libssh2`: 90 of the 531 commits upstream made after 1.11.1 in files we compile, ported one by one; nine of them close
  published security advisories. No libssh2 release contains them yet. The verdict on each commit is in `research.md`; what was
  taken, what was not and why, and our own additions are in the vendored `readme.txt`.
- A link, real path or file handle whose length does not fit the reply is refused as a protocol error; nothing behind the packet is
  read (the merged item `sftp-link-length-of-the-reply-is-not-checked`).
- Our own corrections of two upstream commits that would have brought in a crash and a hang (see *Reviews*).
- `src/plugins/sftp/test/run_hostile_packets.cmd`: a hostile and a correct but unusual SSH server, 197 rows.
- `probe/openssh538.py`: 50 MB transfers against a real OpenSSH that renews the keys every megabyte.

### CHANGELOG entry (no `[Unreleased]` section exists - for the maintainer to add)

- **A hostile or broken SFTP server could crash the program or make it read foreign memory** (feature 538): packets, link targets, file
  handles and keys with false lengths are now refused. The fixes libssh2 made since its last release are included. Transfers
  over a connection whose keys are renewed no longer leak memory, can change the cipher, and no longer stop when the server
  sends a keepalive or a message at an unlucky moment. A lost end of a file listing or a closed channel is reported at once
  instead of after the time-out. Remaining limit: cancelling an upload in the middle of a request can still end the connection.

## Measurements

| Check | 1.11.1 as it was | now |
|---|---|---|
| `run_hostile_packets.cmd` | 122 of 197 rows | 197 of 197 |
| real OpenSSH, `RekeyLimit 1M 10s`, 50 MB, four ciphers, password and two kinds of key | 18 of 48 legs (content right, memory leaked) | 48 of 48 |
| randomized correct server, operations that end what they start | 39 of 80 in its mode `all` | 354 of 354 in four modes |

## Checks

- Encoding guard `TOTAL: 0 finding(s)`; `check_vendored_versions` 0; third-party notices unchanged; `build.cmd` succeeded.
- `saltests` 776782 checks, 0 failed (before review 1; no file it compiles changed since).
- `run_hostile_open.cmd` 8 of 8, `run_keyauth.cmd` 7 of 7, plug-in unit harness 280 of 280.
- GUI probes on the build after review 2: 258 PASS 19, FAIL 1; 133 PASS 72, FAIL 4. None of the five is caused by this feature:
  `DROPDIR2` fails by design since 279; `P1`, `P5`, `P5M` and `QRLONG` fail the same with the libssh2 of `main`
  (`regress_133_main.txt`, `regress_133_main2.txt`) - they expect the path limits that features 518 and 528 removed.
- The change of review 3 was not driven in the program: the maintainer's own Tandem Commander was running, and the probes share
  its registry key. That code is covered by the three checks of the table.

## Reviews

Four rounds; details in `fix-log.md`. Two MUST findings, both brought in by upstream's own commits and still in upstream's master:
a crash when a key exchange arrives with half of the next packet (823a2286), and an upload that stops when the server renews the
keys (5131a70a).

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- 105 bytes leaked by each key exchange; the block size was read before the cipher changed; a too short SFTP packet waited for the
  time-out; an upload stopped behind an unfinished answer to the server, behind a keepalive message or behind a used-up window during a key exchange; an assertion on a length sent by the server (Debug only).

## Owed to a person

One line added to `manual-checks-owed-before-the-next-release`: a large transfer over a real network. The CHANGELOG entry above.

## New Inbox items

- `sftp-closing-a-file-in-the-middle-of-a-send-loses-session` - SFTP: closing a file in the middle of a send loses the session
- `sftp-keepalive-interval-shortens-the-operation-time-out` - SFTP: the keepalive interval shortens the operation time-out

`sftp-short-reply-waits-for-timeout` is probably done by this feature (rows `sftp-length-4`, `version-short`); it was not changed here.
