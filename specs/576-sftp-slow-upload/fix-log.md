# Fix log - feature 576

Backlog item `sftp-healthy-slow-upload-given-up-and-last-gaps-of-575`. HEAD at the start: 42027dc64.

## Measured before the change (2027-01-02)

All six sites stand in the code as the item says. Points 1 and 2 driven with the new rows of the hostile suite against the unchanged link, time-out 1 s:

| Row | Result |
|---|---|
| `upload-after-download` (200 kB/s, 1,000,000 bytes) | time-out after 4.2 s (*Crumbs*) |
| `upload-after-download-4k` (4 kB/s, 36,000 bytes) | time-out after 1.1 s (*Deadline*) |
| `slow-answer-4k`, `slow-answer-4k-ctr` (one answer of 32,000 bytes) | time-out after 4.0 s |
| `slow-listing-answer-4k` (one answer with 100 names, 31 kB) | time-out after 4.1 s |
| `crumbs-nothing-in-parts`, `-mkdir` (empty messages of 3,000 bytes in parts) | end after 4.0 s, as they should |

`SIO_TCP_INFO` on loopback: `BytesOut - BytesInFlight` follows a receiver of 4 kB/s in steps of 1-4 kB while `send()` is silent.

## The plan and the consultants

Both (agy, codex) answered the question about points 1 and 2. Taken over: confirmed writes must not count twice; the number of the request is read first; rubbish behind
the declared data does not count; bytes of an unfinished message are only looked at, never booked and taken back (the debt fell on another file, and an unsigned
number turned over); data sent again are taken off; an answer that is here in part is not waited for; a server that takes and confirms nothing (one write
counts, not fifty-six). Not taken over: small writes whose size follows the speed (research 1, *Alternatives*).
