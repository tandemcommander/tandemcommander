---
title: Undelete can write a damaged file after Retry on a write error
type: bug
status: rejected
severity: 6
area: other-plugins
source: review:554
who: agent
created: 2026-12-26
updated: 2026-12-27
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: merged into unpack-repeated-after-cancel-leaves-or-deletes-an-empty, which holds its whole text; maintainer 2026-12-27
---

# Undelete can write a damaged file after Retry on a write error

## Problem

When writing a restored file fails (disk full, network share gone) and the user presses *Retry*, the target is opened again with `CREATE_ALWAYS`, which empties it, and the writing goes on at the old offset. The start of the restored file would then be zeros and nothing would say so.

## Evidence

Found by reading in the independent verification of feature 554, at 5451dded9; NOT measured. `SafeFileCreate` stores `dwCreationDisposition = CREATE_ALWAYS` (`src/safefile.cpp:853`); after *Retry*, `SafeFileWrite` closes the file and calls `SalCreateFile` with that stored value, then moves to the old offset (about lines 1108-1125). Callers in the shipped plug-ins: Undelete (`src/plugins/undelete/restore.cpp:478`, `fs2.cpp:1146`, `fs2.cpp:1263`). In the code since the initial commit, not caused by 554.

## Expected

After *Retry* the restored file is the same as without an error, or the restore ends with a message; a file with a lost start is never left as if it were good. First measured on the present build (a small volume filled during a restore, space freed before *Retry*).

## Log

- 2026-12-26 — created (source review:554)
- 2026-12-26 — moved to Next position 2
- 2026-12-27 — moved to Rejected: merged into unpack-repeated-after-cancel-leaves-or-deletes-an-empty, which holds its whole text; maintainer 2026-12-27
