---
title: SFTP: the host key the user accepted is not the key the retry connection checks
type: bug
status: in-progress
severity: 7
area: sftp
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-14
verified: 2026-12-14 648aa48e
effort: S
feature: 487
related: []
depends-on: []
reason: -
---

# SFTP: the host key the user accepted is not the key the retry connection checks

## Problem

After the user approves an unknown or changed host key (*Trust* or *Once*), `Connect()` sets a plain
BOOL `TrustHostKeyOnce` and reconnects; `EvaluateHostKey()` then accepts any key that is not an
exact match, without comparing it with the approved one. The flag also covers the passphrase and
password retry rounds. An active man-in-the-middle can relay the first round to the real server (so
the user verifies the genuine fingerprint) and present its own key in the second round, which then
receives the password or the key authentication.

## Evidence

Analysis: [Codex](../../../analysis/2026_12_13/analysis_codex_sol_6_2_high_2026_12_13.md) SEC-02; [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-009

Verified at 1c165131 by reading: `src/plugins/sftp/session.cpp:697-703` `EvaluateHostKey` (the
`TrustHostKeyOnce` branch), `:1133` (reset only at the start of `Connect`), `:1154-1170` (both
choices set the flag, then a new connection), `:1172-1197` (further reconnecting rounds). Unchanged
since c2e33e6a. Antigravity's fix "set the flag only for Once" is not enough on its own.

## Expected

The approval is bound to the exact key blob (and host:port) the user saw; a later round accepts
only that blob (*Trust*: it is in the store, so an exact match suffices; *Once*: compare with the
remembered key); any other key brings the question back or fails. A probe with a test server that
presents key A and then key B in the next round must be refused or asked again.

## Notes

Severity 7: needs an active network attacker and an unknown or changed key at that moment; the
consequence is credentials sent to the wrong party.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
- 2026-12-14 — verified at 648aa48e: reproduced at 648aa48e: probe sftp487 (paramiko server presenting key A then key B) - Once or Trust on A, the password went to key B with no question; 7 PASS / 3 FAIL
- 2026-12-14 — run started, feature 487
