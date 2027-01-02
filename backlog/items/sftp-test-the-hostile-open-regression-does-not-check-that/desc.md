---
title: SFTP test: the hostile-open regression does not check that okbad reaches the OK branch
type: tech-debt
status: new
severity: 1
area: sftp
source: review:476
who: agent
created: 2026-12-14
updated: 2027-01-02
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# SFTP test: the hostile-open regression does not check that okbad reaches the OK branch

## Problem

The CVE-2026-66032 regression of feature 476 (`src/plugins/sftp/test/run_hostile_open.cmd`)
passes its `okbad` rows when the open fails without a double free. It does not check that the
failure came from the FX_OK branch (the code the CVE was in). If a later libssh2 or a harness
change made `okbad` fail earlier - as the `okdrop` row already does on loopback - both rows would
still pass while proving nothing; only a negative control against the unpatched code shows it.

## Evidence

Review 2 of feature 476, NOTE 1 (`specs/476-sftp-open-double-free/fix-log.md`, *Review*), at
b2acc15d: `src/plugins/sftp/test/hostile_open.c` `main()` judges a row only by "a handle or not" and the
tracker; `hostile_open_server.py` `ROWS` carries only the expected result. After the fix the
`okbad` rows end with rc -31 "Failed opening remote file" and sftp errno 0
(`specs/476-sftp-open-double-free/probe/result_after.txt`), which is the FX_OK branch's signature.

## Expected

The `okbad` rows also require the FX_OK branch's signature (rc -31 with sftp errno 0, or a
better marker if a newer libssh2 reports the real error - see
`sftp-an-open-that-fails-after-an-ok-reply-hides-the-real`), so a row that fails earlier is a FAIL.

## Notes

Severity 1: test strength only. Do it when the vendored libssh2 is updated
(`update-vendored-zlib-sqlite-libssh2`) - the update must keep this regression meaningful.

## Log

- 2026-12-14 — created (source review:476)
- 2026-12-14 — set related=update-vendored-zlib-sqlite-libssh2,sftp-an-open-that-fails-after-an-ok-reply-hides-the-real
- 2026-12-22 — related item update-vendored-zlib-sqlite-libssh2 done in feature 532
- 2027-01-02 — related item sftp-an-open-that-fails-after-an-ok-reply-hides-the-real closed: fixed by feature 573: libssh2 replaced by libssh, OK is no answer to an open; maintainer 2027-01-02
