# Fix log - 487-sftp-hostkey-approval

Backlog item `sftp-an-accepted-host-key-is-not-the-key-the-retry-checks` (severity 7, source
`analysis:2026_12_13`, Codex SEC-02 / Antigravity TC-SEC-009). No maintainer decisions.

## Measurement before (HEAD 648aa48e, Debug x64 build of HEAD)

Site: `src/plugins/sftp/session.cpp` - `CSFTPSession::EvaluateHostKey` accepted any key the trust
store did not match while `TrustHostKeyOnce` was set; `CSFTPSession::Connect` set the flag for both
*Trust* and *Once* and re-ran the attempt (a new TCP + SSH connection) for up to 5 rounds.
Reachable from every SFTP connect (typed `sftp:` address, bookmark; `fs.cpp` `Session.Connect`),
plug-in on by default.

New probe `probe/sftp487_probe.ps1` + server `probe/swapsftp.py` (paramiko 5.0.0; mode `swap` =
ECDSA key A on the first SSH connection, key B on every later one; `same` = A always; logs every
password with the connection and key that received it):

```text
powershell -File tools\run_on_hidden_desktop.ps1 -Log <dir>\result_before.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File <dir>\sftp487_probe.ps1 -Exe D:\Projects\tandemcommander\build\tandemcommander\Debug_x64\tandemcommander.exe -Label before"
```

Result `probe/result_before.txt`: 7 PASS / 3 FAIL (with END rows).
- SAME-ONCE, SAME-TRUST PASS (one dialog, connected, password on A).
- SWAP-ONCE FAIL: dialogs [A->once]; connections A, B; **password received with key B**; connected.
- SWAP-TRUST FAIL: dialogs [A->trust]; the same - B accepted silently although the store held A.
- SWAP-TWICE FAIL: no second question.

(The probe was run from a copy under `%TEMP%` before the branch existed; the copy is the file
committed here.)

## Decisions (spec Clarifications)

- Another key in a later round brings the question back in the warning ("HOST KEY HAS CHANGED")
  variant with the approved fingerprint as the previous one; no new UI text.
- The approval = whole base64 blob + host (byte for byte) + port; cleared at every `Connect`.
- *Trust* stores the whole pending blob (no longer the dialog's 4096-character copy).
- Pure rule `src/common/salsshhostkey.h`, saltests `sshhostkey487_tests.inc`.

## Implementation

- `src/common/salsshhostkey.h` (new, header-only): `SalSshHostKeyApprovalCovers` (approval host +
  port + whole base64 blob, byte for byte; NULL / empty never covers) and `SalSshHostKeyAskAsChanged`.
- `src/plugins/sftp/session.h`: `TrustHostKeyOnce` replaced by `ApprovedHostKeyB64`, `ApprovedHost`,
  `ApprovedPort`, `ApprovedHostKeyFingerprint`, `PendingHostKeyB64`; `CSFTPHostKeyPrompt::KeyB64[4096]`
  removed; `ClearHostKeyApproval()`.
- `src/plugins/sftp/session.cpp`: `EvaluateHostKey` accepts a non-matching key only under the rule;
  otherwise logs "differs from the key accepted for this connection" (when an approval exists), asks
  in the warning variant with the approved fingerprint as "Stored fingerprint", and keeps the whole
  blob (ownership of the base64 buffer moved, no copy cut to a buffer). `Connect` clears the
  approval at its start; *Trust* stores the pending blob; *Trust* / *Once* move it into the approval
  (set whatever `Trust` returned); a missing pending key fails closed. Destructor frees all.
- `src/saltests/sshhostkey487_tests.inc` + 2 lines in `saltests.cpp`: 14 checks incl. a negative
  control function (the flag rule) that must miss refusals.
- Callers enumerated (research R5): `ConnectAttempt` only under `Connect`; `CSFTPSession::Connect`
  only from `fs.cpp` and `Reconnect` (no caller); trust store always `HostKeys`.

## Measurement after

`.\build.cmd` -> BUILD SUCCEEDED; `saltests.exe` -> `saltests: 659028 checks, 0 failed` (14 of them
new, `TestSshHostKey487`).

Probe `probe/result_after.txt` (same command, `-Label after`, from `specs\487-sftp-hostkey-approval\probe`):
10 PASS / 0 FAIL.
- SAME-ONCE / SAME-TRUST: [A->once] / [A->trust], connections AA, password on A, connected.
- SWAP-ONCE: [A->once, B(changed from A)->cancel]; connections AB; passwords on B: 0; not connected.
- SWAP-TRUST: [A->trust, B(changed from A)->cancel]; the same.
- SWAP-TWICE: [A->once, B(changed from A)->once]; connections ABB; password on 3 key B - only after B
  was approved; connected.

Probe fix on the way: the first after-run read the warning dialog's FIRST fingerprint (the stored /
approved one) and reported "A(changed)" for the second dialog - 7 / 3 with the right behaviour (no
password on B). The probe now takes the last fingerprint ("Server now presents") and also checks that
the previous one is A (the before-run had one dialog per row, so its verdicts are unaffected).

## Negative control

`SalSshHostKeyApprovalCovers` weakened to the flag rule (`return approvedKeyB64 != NULL;`, working
tree only, restored with `git checkout HEAD -- src/common/salsshhostkey.h`), rebuilt:
- saltests: `659028 checks, 3 failed` (lines 53, 55, 58 of `sshhostkey487_tests.inc`);
- probe `probe/result_negative.txt` (final probe): 7 PASS / 3 FAIL - SWAP-ONCE / SWAP-TRUST /
  SWAP-TWICE: one dialog, password on key B, as at HEAD 648aa48e.
Rebuilt after the restore: saltests 659,028 / 0; probe 10 / 0 again.

## Regression

- Feature 477's probe (`specs/477-sftp-view-cache-escape/probe/sftp477_probe.ps1`, paramiko
  `dotsftp.py`, host key + password per row): 8 PASS / 0 FAIL (CTL, ESC, VICTIM, DEEP + END rows).
- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- FR-007: `git diff main -- src/plugins/sftp/lang src/plugins/sftp/sftp.rc src/plugins/sftp/sftp.rc2`
  empty - no UI text, no `.slt` refresh.

## Findings fixed on the way

- Severity 2: *Trust* stored the dialog's copy of the key blob (`char KeyB64[4096]`, `lstrcpynA`): a
  longer blob would be stored cut and never match again. Not reachable with the accepted key types
  (RSA up to 16384 bits is about 2.8 KB of base64). Now the whole heap blob is stored (covered by the
  SAME-TRUST row: stored and matched in the next round).

## Review

Review 1 (independent refute-first agent, about 6 min): **no MUST, no SHOULD.** It re-ran saltests
(659,028 / 0) and the probe on the branch build (10 / 0, registry identical), enumerated the callers
itself (`fs.cpp` `EnsureConnected`, `Reconnect`; worker joined before the UI reads the fields), and
found no other use of `TrustHostKeyOnce` / `HostKeyInfo.KeyB64`. NOTEs (severity 1-3 - by the
maintainer's rule of 2026-12-06 / 12-08 recorded in the Inbox, not fixed in this run):
- NOTE 1 (severity 2): after *Once*, a different key is shown in the "HAS CHANGED ... Stored fingerprint"
  wording although the approved key was never stored - the spec's choice (FR-007, no new UI text).
- NOTE 2 (severity 1): `_strdup(Params.Host)` failing makes the same key asked about again as "changed
  from" itself - refuses, misleading text only. NOTE 1 + 2 -> Inbox
  `sftp-key-changed-after-once-shown-as-stored-fingerprint`.
- NOTE 3 (severity 2): the probe drives password login only; passphrase retry and password-fallback rounds
  pass the same check in code but are not driven -> Inbox
  `sftp-host-key-probe-drives-no-key-authentication-rounds`.
- NOTE 4 (informational): the saltests "negative control" is a local copy of the flag rule, i.e. it
  shows the cases separate the rules; the real negative control is the weakened shipped header above.
  No change.
