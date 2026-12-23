---
title: SFTP: with keepalive on, the operation time-out comes too early or never
type: bug
status: in-progress
severity: 6
area: sftp
source: review:538
who: agent
created: 2026-12-23
updated: 2026-12-23
verified: 2026-12-23 b43c9849b
effort: M
feature: 541
related: []
depends-on: []
reason: -
---

# SFTP: with keepalive on, the operation time-out comes too early or never

## Problem

The wait for an answer mixes two times - when the next keepalive message is due and when the operation has to give up - so the operation time-out is not kept:
- **too early**: a server that needs longer than the keepalive interval for one answer is reported as timed out, even when the configured time-out is longer; the connection is then treated as lost although the server is only slow;
- **never**: when the keepalive interval is not longer than the time-out, an upload to a server that stops reading but has sent something we have not read yet never times out. The transfer stands still and takes a whole processor core; Cancel is asked only between two buffers, so it does not help.

With the default settings (keepalive 60 s) the second case ends late, but it ends.

## Evidence

Measured in reviews 4 and 6 of feature 538 (`specs/538-sftp-libssh2-fixes/fix-log.md`), with the unpatched libssh2 1.11.1 and with the tree of 538 alike; `src/common/dep/libssh2/src/session.c`, `_libssh2_wait_socket`:
- too early: the wait is cut to the time of the next keepalive, and when the socket stays quiet for that long the function returns `LIBSSH2_ERROR_TIMEOUT` (-9) instead of sending the keepalive and waiting on;
- never: the elapsed time is compared with `api_timeout` only when `seconds_to_next == 0` or the next keepalive is further away than the time-out. The rows `upload-silent-*` of `src/plugins/sftp/test/run_hostile_packets.cmd` run with keepalive 2 s, time-out 4 s and a silence of 25 s: no time-out, the upload went on when the server woke after 25.7 s, with 15 s of processor time in the first 15 s; 1.11.1 was still standing after 40 s.
- The plug-in switches keepalive on in `src/plugins/sftp/session.cpp` (`libssh2_keepalive_config`); both times are user settings.

## Expected

Only the operation time-out ends a wait, and it always does: the elapsed time is checked on every pass, the wait takes the smaller of the two times, and when the keepalive is due first it is sent and the wait goes on. An operation that moves data is not ended by it more often than today. Rows for both cases in `src/plugins/sftp/test/run_hostile_packets.cmd`.

## Decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants the item finished whole (2026-12-23)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, each different and recorded in `fix-log.md`, and ten review rounds with MUST findings (a stop for no progress only when three reviews in a row repeat the same MUST finding unchanged) - more rounds of testing are allowed so that the item closes successfully (2026-12-23)

## Log

- 2026-12-23 — created (source review:538)
- 2026-12-23 — set severity=6, effort=M, title=SFTP: with keepalive on, the operation time-out comes too early or never
- 2026-12-23 — edited Problem
- 2026-12-23 — edited Evidence
- 2026-12-23 — edited Expected
- 2026-12-23 — moved to Next position 1
- 2026-12-23 — maintainer decisions of the batch of 2026-12-23
- 2026-12-23 — verified at b43c9849b: reproduced at b43c9849b: 3 s answer ends with -9 after 2 s; upload to a stopped server never times out, 9.4 s of CPU
- 2026-12-23 — run started, feature 541
