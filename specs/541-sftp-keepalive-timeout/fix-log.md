# Fix log: 541-sftp-keepalive-timeout

Backlog item `sftp-keepalive-interval-shortens-the-operation-time-out`. Measured from commit b43c9849b.

## Before

New rows of `run_hostile_packets.cmd` (keepalive 2 s, time-out 4 s) against the unchanged library, 7 of 19 pass:

| Row | Result before |
|---|---|
| an answer after 3 s (`ka-slow-answer`, `-ctr`) | ends with -9 after 2.0 s |
| `ka-slow-answer-read-limit` (the library's own limit set to 2 s) | ends with -9 after 2.0 s |
| a server that sends other messages and no answer (`ka-no-answer-*`) | no time-out until the server ends after 6.5 s |
| an upload to a server that stopped reading (`ka-upload-stopped*`) | no time-out in 7.0 s, 6.9 s of processor time |
| the same without keepalive (`no-ka-upload-stopped`) | time-out after 4.7 s, 4.7 s of processor time |
| keepalive 3,000,000 s (`ka-very-long-interval`) | no time-out: the interval in ms overflows |

## After

- The operation time-out alone ends a wait; the keepalive message is sent and the wait goes on.
- `run_hostile_packets.cmd` **218 of 218** (unchanged library 202, with the processor time checked in every row);
  dead operations end after 4.0 s with 0 to 16 ms of processor time.
- `run_hostile_open.cmd` 8 of 8, `run_keyauth.cmd` 7 of 7, `build_and_run.cmd` 280 of 280.
- `probe/random541.py`, a correct server with random habits: 90 of 90 (unchanged library 32 of 45).
- GUI probe 133 (`probe/regress_133.txt`): PASS 72, FAIL 4 - `P1`, `P5`, `P5M` and `QRLONG`, the same four that fail without
  this feature (record of 538); registry restored and identical.
- A real OpenSSH server (`openssh538.py --mb 6` of 538): 48 of 48 legs in 24 s. Encoding guard 0 findings, `build.cmd` succeeded.

## Decisions and traps

- **"Check the elapsed time on every pass" alone would be a regression**: 1.11.1 counts from the start of the call, and with a
  short keepalive interval it never looked. A slow transfer that works today would have been cut. So the time counts from the last
  moved channel data, and the rule of 1.11.1 stays where it applies (disconnecting relies on it: rows `*-disconnect`).
- **The library has a second limit**: `packet_read_timeout`, 60 s, looked at whenever a request is asked again. The keepalive
  passes ask it again, so with a time-out above 60 s an open, a listing or a stat would have ended at 60 s.

## Findings fixed on the way (severity 5 or less)

- Found by `random541.py`, seed 7, in the unchanged library as well (7 of 24 runs): with the window used up and our own answer
  blocked, `_libssh2_channel_write()` added "until readable" and the wait was a busy loop (3 s of processor time). Now only what the
  read itself asked for.
- The time-out was counted in whole seconds and came up to one second early: `ka-slow-answer-busy` once ended after 3.0 s of 4. Now
  milliseconds of a clock that does not jump when the system time is set.
- The processor time is now checked in every row; four rows of 538 were busy loops in the unchanged library.

## Review

- Second opinions: `agy` was at its quota and `codex` answered without reviewing anything; neither changed a file.
