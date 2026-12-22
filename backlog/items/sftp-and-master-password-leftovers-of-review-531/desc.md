---
title: SFTP and Master Password: small leftovers of the second review of 531 (check record, none requests, removal text)
type: bug
status: new
severity: 3
area: sftp
source: review:531
who: agent
created: 2026-12-22
updated: 2026-12-22
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# SFTP and Master Password: small leftovers of the second review of 531 (check record, none requests, removal text)

## Problem

Small things remain in the login and the saved passwords, none met in ordinary use:

1. With both check records of the Master Password stored (an older version ran at the same time) and a failure of the system's
   cryptography at the moment the password is entered, the next save keeps the record of another password: the right one is
   refused from then on.
2. A configuration of 0.6.1 with both forms of an SFTP password and a damaged Master Password record: SFTP keeps the value without
   a Master Password, which may be the older one, and drops the other.
3. After each accepted login step the program sends one more `none` request. A server with a limit of one attempt may disconnect.
4. A server that goes silent during the password step costs the operation timeout twice before the error is shown.
5. A refused removal of the Master Password shows only the text of Windows (error 6000), not that it stays in use.
6. The portable edition stores a password it can open with Windows data protection in the scrambled form at the next save;
   `PRIVACY.md` does not mention this case.

## Evidence

Review round 2 of feature 531, at b1913f3fe, all by reading: (1) `CPasswordManager::EnterMasterPassword` in `src/pwdmngr.cpp`
ignores the result of `CreateMasterPasswordCheck`, `Save` then deletes the old record; (2) `LoadServer` and `SaveConfiguration` in
`src/plugins/sftp/sftp.cpp`: the plug-in sees `IsUsingMasterPassword()` FALSE both after a removal and with a damaged record, the
core can tell them apart (`Use Master Password` is 1 with no valid record); (3), (4) `QueryAuthMethods` called by
`CSFTPSession::AuthenticateSteps` in `src/plugins/sftp/session.cpp`; (5) `CPasswordManager::SetMasterPassword`.

## Expected

The right Master Password is never refused; the newer password is not dropped; no request the server may count as an attempt, or
the reason why it is needed; one timeout; a message that says the Master Password stays; the privacy statement names the case.

## Log

- 2026-12-22 — created (source review:531)
