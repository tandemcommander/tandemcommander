# Research - 476 SFTP open double free (CVE-2026-66032)

## R1 - Local patch or a new libssh2

- Decision: upstream's one line (`data = NULL;` after `LIBSSH2_FREE(session, data)` in the FX_OK
  branch of `sftp_open()`), marked "Tandem Commander local patch (feature 476)".
- Rationale: the item's *Notes* ask for the urgent part on its own, first; a library update means
  re-applying the local patches of 051 and 217 and is the item `update-vendored-zlib-sqlite-libssh2`.
- Alternatives: vendor a later release (rejected here - scope of the related item).

## R2 - Why "FX_OK then disconnect" did not reproduce on loopback

- Measured at 44e46444 (fix-log): with a pause between the STATUS and the end of the connection,
  the blocking session's wait for the HANDLE returns EAGAIN first, `sftp_open()` returns with
  `open_state = sent`, and the blocking wrapper re-enters it on the path that waits for HANDLE or
  STATUS - no second free. Without a pause, `_libssh2_channel_read` drains the transport until it
  fails while the STATUS is still being read, so the open fails before the FX_OK branch.
- The second free needs the HANDLE wait to fail in the same call that consumed the STATUS. An
  invalid SFTP packet behind the STATUS in the same send does that deterministically
  (`sftp_packet_read` → "Invalid SFTP packet size", LIBSSH2_ERROR_ALLOC). Upstream's advisory
  names "any error other than EAGAIN or BUFFER_TOO_SMALL"; the disconnect is its example.

## R3 - Detecting the double free

- Decision: a tracking allocator through `libssh2_session_init_ex`: a free of a block that is not
  live is reported and not passed to the CRT; at the end every block must be freed; plus
  `_CrtCheckMemory()` under the Debug CRT.
- Rationale: deterministic and safe (the Debug CRT's own reaction to a double free is an assertion
  box or nothing, depending on the heap state); the product's default allocators are the same CRT
  `malloc` / `free`.

## R4 - Other sites of the same defect class

- `sftp.c` searched for a free of the reply followed within a few lines by a wait into the same
  pointer: only the `sftp_open()` site (fix-log).
