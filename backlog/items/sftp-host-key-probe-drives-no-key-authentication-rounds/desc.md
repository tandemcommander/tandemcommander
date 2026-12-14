---
title: SFTP host-key probe drives no key-authentication rounds
type: tech-debt
status: new
severity: 2
area: tooling
source: review:487
who: agent
created: 2026-12-14
updated: 2026-12-14
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# SFTP host-key probe drives no key-authentication rounds

## Problem

Feature 487's probe (`sftp487_probe.ps1` with the paramiko server `swapsftp.py`) drives password
login only. The other rounds of an SFTP connect that open a new connection after the host-key
question - a passphrase retry for a private key and the password fallback after the server refused
the key - go through the same check in code (`EvaluateHostKey` runs before every authentication), but
no probe shows end to end that a swapped key is asked about there too.

## Evidence

Review 1 of feature 487 (NOTE 3), at bd42b3fe: `src/plugins/sftp/session.cpp`
`CSFTPSession::Connect` (`cpPassphrase`, `cpPassword` rounds) and `ConnectAttempt` (`EvaluateHostKey`
before `Authenticate`); `specs/487-sftp-hostkey-approval/probe/swapsftp.py` offers `password` only.

## Expected

The probe (or a new one) adds rows with key authentication: a server that swaps its key after the
first connection while the client unlocks an encrypted private key (a wrong passphrase first, so a
retry round runs) and while the server refuses the key and offers the password - in every row no
authentication reaches the swapped key before the user approves it.

## Notes

Severity 2: test coverage only; the code path is the same as the probed one.

## Log

- 2026-12-14 — created (source review:487)
