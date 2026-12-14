---
title: SFTP: a key changed after Connect Once is shown against a stored fingerprint
type: bug
status: new
severity: 2
area: sftp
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

# SFTP: a key changed after Connect Once is shown against a stored fingerprint

## Problem

Feature 487 asks again when a later round of one SFTP connect presents a key other than the one the
user approved, using the warning variant of the host-key dialog with the approved key as the previous
one. After *Connect Once* that key was never stored, yet the dialog says "The ... host key for ...
has CHANGED since you last connected. Stored fingerprint: ...". The warning errs on the cautious
side, but the wording is inaccurate. The same text appears when the approval's host copy could not be
allocated (out of memory): the very same key is then asked about again as "changed from" itself.

## Evidence

Review 1 of feature 487 (NOTE 1, NOTE 2), at bd42b3fe: `src/plugins/sftp/session.cpp:735`
(`HostKeyInfo.Changed = SalSshHostKeyAskAsChanged(m == hkmMismatch, approved)`, the approved
fingerprint copied into `StoredFingerprint`), `:1212` (`ApprovedHost = _strdup(Params.Host)`, NULL on no
memory); text `IDS_HOSTKEY_CHANGEDTEXT` in `src/plugins/sftp/lang/lang.rc2`. Probe
`specs/487-sftp-hostkey-approval/probe/sftp487_probe.ps1` row SWAP-ONCE shows the second dialog.

## Expected

When the previous key was approved during this connect and not stored, the warning names it as the
key accepted moments ago (e.g. "The server presented a different key than the one you accepted for
this connection"), not as a stored one; the out-of-memory case ends the connect with an error instead of
asking about the same key again. Translations refreshed (a new or changed UI text).

## Notes

Severity 2: wording only; the security behaviour (nothing sent before a new decision) is right.
Feature 487 kept the existing text on purpose (its FR-007: no new UI text).

## Log

- 2026-12-14 — created (source review:487)
