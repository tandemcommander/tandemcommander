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

## Measurement after

## Negative control

## Regression

## Findings fixed on the way

## Review
