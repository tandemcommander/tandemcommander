# Closing report - 487-sftp-hostkey-approval
Backlog item: sftp-an-accepted-host-key-is-not-the-key-the-retry-checks - SFTP: the host key the user accepted is not the key the retry connection checks
Outcome: closed

## What changed

- After *Trust and Store* or *Connect Once* on an unknown or changed host key, the later rounds of the
  same SFTP connect (the login, passphrase retries, the password fallback - each a new connection)
  accept only exactly the approved key (whole base64 blob, host, port). Any other key brings the
  question back in the warning variant ("WARNING: HOST KEY HAS CHANGED", the approved fingerprint as
  the previous one) and a log line; nothing is sent on that connection. An approval lasts one connect.
- New header-only rule `src/common/salsshhostkey.h` (`SalSshHostKeyApprovalCovers`,
  `SalSshHostKeyAskAsChanged`) with 14 saltests checks (`src/saltests/sshhostkey487_tests.inc`).
- `src/plugins/sftp/session.h` / `session.cpp`: `TrustHostKeyOnce` replaced by the approval and the
  pending key; *Trust* stores the whole blob.
- No UI text, no plug-in API, no stored-data change; no `.slt` refresh needed.

## Measurements (before / after, commands)

Probe `specs/487-sftp-hostkey-approval/probe/sftp487_probe.ps1` (hidden desktop, paramiko server
`swapsftp.py`: mode `swap` = key A on the first connection, key B later; `same` = A always):

```text
powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\487-sftp-hostkey-approval\probe\result_<label>.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\487-sftp-hostkey-approval\probe\sftp487_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label <label>"
```

- Before (HEAD 648aa48e): 7 PASS / 3 FAIL - SWAP-ONCE and SWAP-TRUST: one dialog (A), the password
  received by key B, connected; SWAP-TWICE: no second question.
- After: 10 PASS / 0 FAIL - SWAP-ONCE / SWAP-TRUST: second dialog B "changed from A", Abort, no password
  on B; SWAP-TWICE: password on B only after the user approved B; SAME rows unchanged (one dialog).
- Negative control (rule weakened to the old flag): 7 / 3 again; saltests 3 failed.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`
- `.\build.cmd` (Debug x64) -> `BUILD SUCCEEDED`
- `saltests.exe` -> `saltests: 659028 checks, 0 failed`
- Probe 487: 10 / 0; feature 477's SFTP probe (regression of the connect path): 8 / 0
- FR-007: no change under `src/plugins/sftp/lang`, `sftp.rc`, `sftp.rc2`

## Reviews (findings and what was done)

Review 1: no MUST, no SHOULD; re-ran saltests and the probe (10 / 0). NOTEs of severity 1-3, recorded
in the Inbox by the maintainer's rule (low-severity findings to the Inbox): the "Stored fingerprint"
wording after *Once* and the out-of-memory variant of it; the key-authentication rounds not driven by a
probe. NOTE 4 informational (the saltests negative control is a local copy of the flag rule; the real
negative control is the weakened header run).

## Owed to a person (the lines added to the release checklist)

None to the release checklist: every row was driven on the hidden desktop (dialog buttons by
BM_CLICK, the password by WM_SETTEXT; no real keyboard or clipboard needed).

The CHANGELOG has no `## [Unreleased]` section (the 0.6.0 section is released); the entry for the
maintainer to add under the next version:

```text
- **An SFTP host key you approved was not the only key the connection accepted** (feature 487).
  - **Before:** after you checked an unknown or changed server key and chose *Trust and Store* or *Connect Once*, the plug-in opened a new connection to log in and accepted whatever key that connection presented. An attacker between you and the server could show the real key first and then its own, and receive your password or key login.
  - **Now:** only exactly the key you approved (for that server and port) is accepted during the rest of the connect. Any other key brings the warning "HOST KEY HAS CHANGED" back, with the key you approved shown as the previous one, and nothing is sent until you decide. Limits: after *Connect Once* the warning calls the approved key "Stored fingerprint" although it was not stored.
```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- Severity 2: *Trust* stored the dialog's copy of the key blob (`char KeyB64[4096]`, cut by
  `lstrcpynA`); now the whole heap blob (not reachable with the accepted key types before either).
- The probe's own fingerprint reading (first vs last fingerprint of the warning) - fixed before the
  after-run was recorded.

## New Inbox items (slug - title)

- `sftp-key-changed-after-once-shown-as-stored-fingerprint` - SFTP: a key changed after Connect Once is shown against a stored fingerprint
- `sftp-host-key-probe-drives-no-key-authentication-rounds` - SFTP host-key probe drives no key-authentication rounds
