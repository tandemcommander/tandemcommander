# Closing report - 476-sftp-open-double-free
Backlog item: sftp-libssh2-frees-a-server-reply-twice-cve-2026-66032 - SFTP: libssh2 frees a server reply twice when an open fails after an OK status
Outcome: closed

## What changed

- `src/common/dep/libssh2/src/sftp.c` `sftp_open()`: `data = NULL;` after the STATUS FX_OK reply is
  freed and before the wait for the HANDLE - upstream commit 5e4776146552d898b9c0e1b313cd093fa8dc92d0,
  marked "Tandem Commander local patch (feature 476)" (CVE-2026-66032, GHSA-83r8-6c29-8gwr).
- `src/common/dep/libssh2/readme.txt` *Local patches*: the 476 patch (CVE, commit, when to drop it, the
  regression), and the local patches of feature 217 that the list had missed.
- New regression `src/plugins/sftp/test/run_hostile_open.cmd` + `hostile_open.c` (client compiled with the
  vendored libssh2, tracking allocator, Debug CRT heap check) + `hostile_open_server.py` (paramiko server
  speaking raw SFTP; rows okbad, okdrop, okhandle, nofile for opendir and open). Optional argument: another
  libssh2 folder (negative control).

## Measurements (before / after, commands)

- `cmd /c src\plugins\sftp\test\run_hostile_open.cmd`: before (44e46444) 6 / 8 - `opendir okbad`,
  `open okbad` FAIL with `double-free: libssh2 freed <ptr>, which is not a live block of this session`
  (`probe/result_before.txt`); after 8 / 8 (`probe/result_after.txt`).
- Negative control: the parent of the fix commit's libssh2 in a worktree → 6 / 8, the same two rows
  (`probe/result_negative.txt`); both reviewers repeated it from `main`'s tree.
- The item's own scenario (FX_OK, then the connection ends) does not reach the second free on loopback
  (fix-log: three measured variants); it is a row that must give a clean error (it does, before and after).

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` → `TOTAL: 0 finding(s)`.
- `.\build.cmd` → BUILD SUCCEEDED; `sftp.spl` rebuilt after the edit.
- `saltests` → `saltests: 658123 checks, 0 failed`.
- Feature 258's GUI probe on the hidden desktop → 19 / 1, the FAIL is DROPDIR2, superseded by design since
  279 (279's own run: the same 19 / 1); registry restored and identical (`probe/regress_258.txt`).
- `src/plugins/sftp/test/build_and_run.cmd` → 265 passed, 0 failed.

## Reviews (findings and what was done)

- Review 1: no MUST / SHOULD. NOTEs: stale harness headers, okdrop's meaning, a temp folder left on a failed
  compile - fixed (commit b2acc15d); the CHANGELOG entry - below; FX_OK twice then an error waits out the
  timeout (pre-existing) - Inbox.
- Review 2: no MUST / SHOULD; review 1's fixes confirmed. NOTEs of severity 1-2 to the Inbox (the okbad rows'
  branch check, the hidden real error); the advisory-id remark is information only.

## Owed to a person (the lines added to the release checklist)

- No check of the release checklist: the change is not visible in the GUI and was verified on the build.
- `CHANGELOG.md` has no `## [Unreleased]` section: add this entry under the next release's heading:

  ```text
  - **A hostile SFTP server could corrupt the program's memory when a folder was listed or a file opened** (feature 476).
    - **Before:** a server that answered the open with an "OK" status and then failed the reply that should follow made the SFTP plug-in free the same memory twice (CVE-2026-66032 in the bundled libssh2 1.11.1) - heap corruption chosen by the server, after a login it accepts.
    - **Now:** the reply is freed once and the open fails with an error. The bundled libssh2 carries the upstream fix as a local patch. Limits: the library is still 1.11.1 with this and the earlier local patches; in that case the error is reported as a protocol error rather than the real cause.
  ```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- Severity 2: `readme.txt` *Local patches* did not list feature 217's patches of `wincng.c` / `session.c` -
  an update following the readme would have dropped them. Listed (checked against the source markers).

## New Inbox items (slug - title)

- `sftp-an-open-that-fails-after-an-ok-reply-hides-the-real` - SFTP: an open that fails after an OK reply hides the real error or waits out the timeout
- `sftp-test-the-hostile-open-regression-does-not-check-that` - SFTP test: the hostile-open regression does not check that okbad reaches the OK branch
