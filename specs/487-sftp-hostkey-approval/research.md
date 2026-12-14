# Research - 487 SFTP host-key approval

## R1 - What did the flag cover?

- Decision: replace `BOOL TrustHostKeyOnce` by an approval of one exact key.
- Rationale: measured at 648aa48e (`probe/result_before.txt`): `Connect` sets the flag for both
  *Trust* and *Once* and re-runs `ConnectAttempt` (a new TCP + SSH connection each round, up to 5
  rounds: host key, passphrase retries, password fallback); `EvaluateHostKey` accepted any key that
  is not an exact store match while the flag is set. SWAP-ONCE and SWAP-TRUST: one dialog (A), the
  password received by key B.
- Alternatives: "set the flag only for Once" (Antigravity TC-SEC-009) - the *Once* case stays open
  (the item says so); comparing fingerprints - a fingerprint is derived, the blob is the identity.

## R2 - Ask again or fail?

- Decision: ask again, warning variant, approved fingerprint as the previous one.
- Rationale: the item allows either; the warning variant exists and is the strongest existing
  signal; failing outright would need a new message (a new UI string) and would refuse the user who
  deliberately accepts a server that legitimately rotated during the connect.
- Alternatives: fail with `IDS_ERR_HOSTKEYDECLINED` - says "not accepted" although the user accepted;
  ask with the plain "unknown" variant - hides that the key changed within seconds.

## R3 - Which blob does *Trust* store?

- Decision: the whole blob kept on the heap by `EvaluateHostKey` (`PendingHostKeyB64`).
- Rationale: the dialog data held a `char KeyB64[4096]` filled by `lstrcpynA` - a longer blob would
  be stored cut and never match again. Not reachable with the accepted key types (RSA up to 16384 bits
  gives about 2.8 KB of base64), but the approval must hold the exact key, so the whole one is kept.

## R4 - Reconnect

- Decision: every `Connect` (also `Reconnect`) starts with no approval.
- Rationale: unchanged behaviour: *Once* asked again on a new connect before (the flag was reset at the
  start of `Connect`).

## R5 - Callers

`ConnectAttempt` is called only by `SFTPConnectThreadProc` and the fallback of
`RunConnectAttemptOnWorker`, both under `Connect`; `CSFTPSession::Connect` is called only by
`fs.cpp` (`Session.Connect(parent, &Params, &HostKeys, ...)`, the panel's connect, also the dead-session
reconnect path of feature 051) and by `CSFTPSession::Reconnect` (no caller in the tree) - the trust
store is always `HostKeys`. `EvaluateHostKey` has one caller
(`ConnectAttempt`). `HostKeyInfo.KeyB64` was read only by `Connect` (`Trust`).
