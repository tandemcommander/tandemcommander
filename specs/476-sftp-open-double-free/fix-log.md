# Fix log - 476-sftp-open-double-free

Backlog item `sftp-libssh2-frees-a-server-reply-twice-cve-2026-66032` - SFTP: libssh2 frees a
server reply twice when an open fails after an OK status (CVE-2026-66032, GHSA-83r8-6c29-8gwr).
The item has no maintainer decisions.

## Measurement at HEAD 44e46444 (before)

- Site unchanged: `src/common/dep/libssh2/src/sftp.c` `sftp_open()` - in the STATUS branch,
  `LIBSSH2_FREE(session, data)` after an FX_OK status, then
  `sftp_packet_require(sftp, SSH_FXP_HANDLE, ..., &data, ...)`, which leaves `data` untouched when
  it fails (`sftp_packet_require`: `return rc` / `LIBSSH2_ERROR_SOCKET_DISCONNECT`); every rc other
  than EAGAIN / BUFFER_TOO_SMALL keeps `badness = 1`, and the badness branch frees `data` again.
- Reachable: the plug-in lists a folder through `libssh2_sftp_opendir` (`session.cpp`, the
  listing) and opens files through `libssh2_sftp_open_ex` (read, write, append); the session is
  blocking with default allocators (`libssh2_session_init_ex(NULL, NULL, NULL, this)`). Any server
  the user connects to can answer this way; a malicious one accepts any login.
- New regression harness (committed with the start of the feature):
  - `src/plugins/sftp/test/hostile_open.c` - a client compiled with the vendored libssh2 sources
    (the plug-in's settings, Debug CRT, /RTC off), with a tracking allocator passed to
    `libssh2_session_init_ex`: a free of a block that is not live is printed as
    `double-free: ...` and never handed to the CRT; every block must be freed at the end;
    `_CrtCheckMemory()`.
  - `src/plugins/sftp/test/hostile_open_server.py` - a paramiko SSH server speaking raw SFTP v3,
    and the runner (a server per row on a free port, 60 s watchdog per client).
  - `src/plugins/sftp/test/run_hostile_open.cmd [libssh2 folder]` - build and run.
- Command: `cmd /c src\plugins\sftp\test\run_hostile_open.cmd` → `probe/result_before.txt`:
  **6 / 8**: `opendir okbad` and `open okbad` FAIL with
  `double-free: libssh2 freed <ptr>, which is not a live block of this session`; the other six
  rows PASS.

### The "FX_OK then disconnect" scenario (the item's wording) - a negative control that did not fail

Recorded as a finding (stop-rules §2.1) and re-thought:

1. First server: STATUS FX_OK, 0.5 s, then `shutdown(SHUT_RDWR)` + `close()` → the rows PASSED at
   the unpatched tree: the client failed with rc -43 "Timeout waiting for status message" - the
   STATUS never reached the open. Windows drops received but unread data when an RST arrives.
2. FIN instead (`shutdown(SHUT_WR)`), 0.5 s and then 5 s pause → still PASS; the client's timing
   showed it waiting 5000 ms: the blocking session's wait for the HANDLE returned **EAGAIN** first,
   `sftp_open()` returned with `open_state = sent`, and the blocking wrapper re-entered it on the
   path that waits for HANDLE or STATUS - which frees nothing twice.
3. FIN straight after the STATUS → the client's channel read drains the transport until it fails
   while the STATUS is still being read: the open fails before the FX_OK branch.

So the second free needs the HANDLE wait to fail **in the same call** that consumed the STATUS.
Scenario `okbad` does that deterministically: STATUS FX_OK and, in the same send, the 9-byte
header of an SFTP packet of length 1 → `sftp_packet_read` "Invalid SFTP packet size"
(LIBSSH2_ERROR_ALLOC) → the double free (the advisory: "any error other than EAGAIN or
BUFFER_TOO_SMALL"; the disconnect is its example). `okdrop` stays a row: the item's *Expected*
(a clean error and no heap corruption) holds for it before and after.

## Audit of the same defect class (T002)

Search of `sftp.c` for a free of the reply followed within 8 lines by `sftp_packet_require(v)`:
only `sftp_open()` (line 1281 → 1284 at HEAD). No other site.

## The fix

`src/common/dep/libssh2/src/sftp.c` `sftp_open()`: `data = NULL;` after the free of the FX_OK
STATUS, with a "Tandem Commander local patch (feature 476)" comment - upstream commit
5e4776146552d898b9c0e1b313cd093fa8dc92d0 ("Prevent dangling pointer by nullifying data (#2180)"),
the same line. The badness branch then frees NULL (`free(NULL)`, harmless; the tracker ignores
it). `readme.txt` *Local patches* lists it with the CVE, the commit, when to drop it and the
harness.

## After

- `cmd /c src\plugins\sftp\test\run_hostile_open.cmd` → `probe/result_after.txt`: **8 / 8**,
  exit 0; `okbad` rows: rc -31 "Failed opening remote file", no double free, no leak, CRT heap
  check sound; `okhandle` (FX_OK then HANDLE) still returns a handle; `nofile` reports sftp errno 2.
- Negative control: `git worktree add <scratchpad>/neg-476 HEAD~1` (the parent of the fix commit),
  `run_hostile_open.cmd <that>\src\common\dep\libssh2` → `probe/result_negative.txt`: **6 / 8**,
  the two `okbad` rows FAIL with `double-free`. Worktree removed.
- `.\build.cmd` → BUILD SUCCEEDED; `sftp.spl` rebuilt (09:09:30, after the edit at 09:08:33).
- `saltests` → `saltests: 658123 checks, 0 failed` (no saltests code changed; run because
  `src/common/dep` changed).
- `python tools/check_encoding.py --strict` → `TOTAL: 0 finding(s)`.
- Plug-in regression on the hidden desktop: feature 258's probe (`sftp258_probe.ps1`, paramiko
  drop server: connect, list, open, copy, move, upload) → `probe/regress_258.txt`: PASS 19,
  FAIL 1 - the FAIL is row DROPDIR2, superseded by design since feature 279 (FEATURE-HISTORY 279;
  279's own run of that probe, `specs/279-sftp-drop-folder-again/probe/regress_258.txt`, shows the
  same 19 / 1). Registry restored and identical.
- `src/plugins/sftp/test/build_and_run.cmd` (the plug-in's pure harness) → 265 passed, 0 failed.

## Findings fixed on the way

- Severity 2: `src/common/dep/libssh2/readme.txt` *Local patches* did not list the local patches
  of feature 217 (`wincng.c` bignum trim + CNG handles, `session.c` host-key destructor) although
  the sources carry them - an update following the readme would have dropped them. Listed now
  (checked against the `feature 217` markers in both files).

## Not a finding

- The harness scripts print `'vswhere.exe' is not recognized` - first taken for a quoting fault of
  the scripts' own vswhere lookup and "fixed" with `call`; measured: the original lookup finds
  Visual Studio, the line comes from Visual Studio's own `vcvars64.bat`. The change was reverted
  (all three scripts as before).

## Translations

None: no UI string, menu or dialog changed.

## Review

### Review 1 (refute-first agent, 2026-12-14)

No MUST, no SHOULD. Re-ran the regression (8 / 8) and its own negative control from
`git archive main src/common/dep/libssh2` (6 / 8, `okbad` double free); compared the line with
upstream commit 5e477614 (identical); walked every path after the patch (badness frees NULL;
BUFFER_TOO_SMALL frees the new packet; EAGAIN frees nothing); added two rows in a temporary copy
(`okshort`: FX_OK then a HANDLE shorter than 10 bytes - clean failure, freed once; `okok`: FX_OK,
FX_OK, error - times out on both trees); re-checked the audit of `sftp.c`, the four callers, the
readme's 217 entries and the 258 probe. NOTEs:

1. Stale header comments of `run_hostile_open.cmd` and `hostile_open.c` (named the disconnect as
   the reproduction) - fixed: both name `okbad` and the condition.
2. `okdrop` passes before the FX_OK branch is reached - fixed: the row prints a note saying so,
   and spec US1 scenario 3 says it (the docstring and this log already did).
3. `run_hostile_open.cmd` left `%TEMP%\sftp_hostile_*` behind when the compile failed - fixed.
4. CHANGELOG has no `## [Unreleased]` section - handled at closing (SKILL.md 8.5: the entry in
   `closing-report.md`, a PERSON line).
5. A server queueing FX_OK twice and then an error makes the open wait out the session timeout
   (15 s) - identical on `main`, upstream behaviour, outside the item; severity 2 and not reachable
   as harm (a timeout, then the session's dead-transport handling of 140) - noted only.

After the fixes: `run_hostile_open.cmd` 8 / 8 (`probe/result_after.txt` rewritten), encoding
guard `TOTAL: 0 finding(s)`.

### Review 2 (refute-first agent, 2026-12-14)

No MUST, no SHOULD. Re-ran 8 / 8 and its own negative control (6 / 8, `okbad` double free);
upstream commit identical; searched every `libssh2/src/*.c` for a free followed by a wait into the
same pointer (only `sftp_open()`); review 1's NOTEs 1-3 confirmed fixed (NOTE 3 tested with a
non-existent libssh2 folder: `COMPILE FAILED`, exit 2, no folder left). NOTEs, all severity 1-2:

1. The `okbad` rows do not check that the failure came from the FX_OK branch - Inbox
   `sftp-test-the-hostile-open-regression-does-not-check-that` (severity 1).
2. The upstream commit message names the repository advisory GHSA-px3w-7g75-hg7w (not public);
   the public id GHSA-83r8-6c29-8gwr cited here is correct - information only.
3. The badness branch replaces the real error (a disconnect included) with SFTP_PROTOCOL -
   pre-existing upstream behaviour; with review 1's NOTE 5 Inbox
   `sftp-an-open-that-fails-after-an-ok-reply-hides-the-real` (severity 2).

By the maintainer's rule (a round with only severity 1-3 findings: Inbox them and close), no
further fixing round.
