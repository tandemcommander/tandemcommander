---
title: SFTP: closing a file in the middle of a send loses the session
type: bug
status: new
severity: 4
area: sftp
source: review:538
who: agent
created: 2026-12-23
updated: 2027-01-01
verified: -
effort: M
feature: -
related: []
depends-on: []
reason: -
---

# SFTP: closing a file in the middle of a send loses the session

## Problem

When a file on an SFTP server is closed while one of its write requests is only partly sent - an upload the user cancels, or one that ends with an error - the close request is written into the middle of the unfinished one. The server waits for the rest, the close ends with the time-out and the whole connection is lost; the next operation has to connect again. No wrong data is reported as complete.

## Evidence

Measured in review 3 of feature 538 with a randomized correct server (`specs/538-sftp-libssh2-fixes/fix-log.md`, *Round 3*), at dcb0da76b and with the unpatched libssh2 1.11.1 alike:
- operation `cancel` (write 200,000 bytes, take the first partial result, close): `cclose fail -9`; one configuration repeated 24 times passed 3 times with 1.11.1 and 2 times with the tree of 538. It needs a window or a packet size of the server that splits a WRITE, or a full send buffer.
- `src/common/dep/libssh2/src/sftp.c` `sftp_close_handle`: sends SSH_FXP_CLOSE through `_libssh2_channel_write` without finishing the request of the handle whose bytes are partly sent (`sftp_write` keeps the rest in the chunk's `sent` / `lefttosend`).
- Once in those runs the packet left half sent was the client's own window adjust, started by a read; the write that followed waited for it until the time-out. It is the deadlock 538 fixed for two other owners of the pending packet.
- Review 6 of 538 met the window adjust again: with a client whose sends are refused or cut short at random, 14 of 91 mixed runs stood still in a download, each time with the 9-byte window adjust pending (`sftp_packet_read`: the adjust gets EAGAIN, `sftp_read` returns the bytes it has, nobody finishes the adjust). Also with 1.11.1; never seen with a real socket.

## Expected

A file closed while a write request is partly sent: the rest of that request goes out first (or the session is ended at once with a reason), the close succeeds and the session can be used further. A window adjust left half sent by a read is finished by the next send. Rows for both in `src/plugins/sftp/test/run_hostile_packets.cmd`.

## Notes

Not driven in the program: how often a real cancelled upload meets it is not known. Upstream's master has the same code.

## Log

- 2026-12-23 — created (source review:538)
- 2026-12-23 — added to Evidence
- 2027-01-01 — related item sftp-session-leak-after-partial-send-or-disconnect closed: fixed by feature 573: libssh2 is gone, the session is freed without the server; maintainer 2027-01-01
