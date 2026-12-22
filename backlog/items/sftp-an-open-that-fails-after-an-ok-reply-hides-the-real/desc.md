---
title: SFTP: an open that fails after an OK reply hides the real error or waits out the timeout
type: bug
status: open
severity: 2
area: sftp
source: review:476
who: agent
created: 2026-12-14
updated: 2026-12-22
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# SFTP: an open that fails after an OK reply hides the real error or waits out the timeout

## Problem

In the vendored libssh2 `sftp_open()`, once a server answers OPEN / OPENDIR with STATUS FX_OK
(a quirk the library tolerates) and the following wait for the HANDLE fails, the error branch
replaces whatever ended the wait - a socket disconnect included - with
`LIBSSH2_ERROR_SFTP_PROTOCOL` "Failed opening remote file". The plug-in treats SFTP_PROTOCOL as a
live session (`SftpRcIsDeadTransport`, feature 140), so a connection lost at that moment is only
found dead at the next request. A server that queues FX_OK twice and then an error status makes
the open wait out the whole session timeout (15 s in the harness, the configured operation timeout
in the plug-in) instead of reporting the status.

## Evidence

Found by the reviews of feature 476 (`specs/476-sftp-open-double-free/fix-log.md`, *Review*:
review 1 NOTE 5, review 2 NOTE 3), at b2acc15d:
- `src/common/dep/libssh2/src/sftp.c` `sftp_open()`: the `badness` branch after the FX_OK STATUS
  calls `_libssh2_error(session, LIBSSH2_ERROR_SFTP_PROTOCOL, "Failed opening remote file")`
  regardless of the rc of `sftp_packet_require`.
- Review 1 added a temporary row `okok` (FX_OK, FX_OK, then an error status) to
  `src/plugins/sftp/test/hostile_open_server.py`: the open timed out after 15 s on both the
  unpatched and the patched tree (identical on `main`; upstream 1.11.1 behaviour).
- Not verified: the plug-in's visible message in either case (no GUI probe was run for it).

## Expected

An open that fails after an FX_OK reply reports the error that ended the wait (a dead transport
is seen as dead at once), and a second FX_OK or an error status after the first ends the open with
that status instead of a timeout - preferably by vendoring an upstream release that handles it
(check first whether upstream changed this) rather than a further local patch.

## Notes

Severity 2: a misleading or late error message, no data at risk; reachable only with an unusual
or hostile server. Likely best done together with `update-vendored-zlib-sqlite-libssh2`.

## Log

- 2026-12-14 — created (source review:476)
- 2026-12-14 — moved to Next
- 2026-12-22 — related item update-vendored-zlib-sqlite-libssh2 done in feature 532
