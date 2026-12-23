# Closing report - 541-sftp-keepalive-timeout
Backlog item: sftp-keepalive-interval-shortens-the-operation-time-out - SFTP: with keepalive on, the operation time-out comes too early or never
Outcome: closed

## What changed

- `src/common/dep/libssh2` (our patch, described in its `readme.txt`): the keepalive interval and the operation time-out are two times.
  Only the time-out ends a wait, and always; the keepalive message is sent and the wait goes on.
- With a keepalive interval up to the time-out, the time counts from the last moved channel data: a slow transfer is not cut. Elsewhere it
  counts from the start of the call, as before.
- A blocked send waits only until the socket is writable; it was a busy loop when the server had sent something.
- `run_hostile_packets.cmd`: 23 new rows; the processor time of every step is checked.

### CHANGELOG entry (no `[Unreleased]` section exists - for the maintainer to add)

- **SFTP: with a keepalive interval shorter than the operation time-out, slow operations failed and dead ones never ended**
  (feature 541): an operation the server answered later than the keepalive interval ended with a time-out, and an upload to a server
  that had stopped reading could wait without end and use a whole processor core. Now only the operation time-out ends an operation, and it
  always does. A transfer that is slow but moves data goes on. Limit: a server that keeps sending data in very small pieces is not timed out.

## Measurements

| Check | before | now |
|---|---|---|
| `run_hostile_packets.cmd` | 203 of 222 rows | 222 of 222 |
| answer after 3 s, keepalive 2 s, time-out 4 s | fails after 2.0 s | succeeds |
| upload to a server that stopped reading, the same times | no time-out in 7 s, 6.9 s of processor time | time-out after 4.0 s, at most 16 ms |
| `probe/random541.py`, a correct server with random habits | 32 of 45 | 90 of 90 |
| real OpenSSH (`openssh538.py --mb 6`) | not measured | 48 of 48 legs |

## Checks

- Encoding guard `TOTAL: 0 finding(s)`; `build.cmd` succeeded.
- `run_hostile_open.cmd` 8 of 8, `run_keyauth.cmd` 7 of 7, `build_and_run.cmd` 280 of 280. `saltests` not run: no file it compiles changed.
- GUI probe 133: PASS 72, FAIL 4 (`P1`, `P5`, `P5M`, `QRLONG`), the same four as without this feature; registry restored.

## Reviews

One round, no MUST. Two SHOULD findings (parts of the fix without a test row) were answered by four rows, each shown to fail with its
part taken out. Details and the notes in `fix-log.md`. `agy` was at its quota, `codex` gave no review.

## Maintainer decisions

One feature, not split: followed. The stop limits of ten: a decision about the procedure, marked so in the spec; no limit was reached.

## Owed to a person

One line added to `manual-checks-owed-before-the-next-release`: a slow line and a lost network with a keepalive of 5 s. The CHANGELOG
entry above.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- A busy loop with the window used up and our own answer blocked; the time-out came up to one second early (whole seconds).

## New Inbox items

None.
