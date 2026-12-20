---
title: Saved FTP and SFTP passwords: DPAPI by default and a stronger key derivation
type: improvement
status: rejected
severity: 5
area: enterprise
source: manual
who: agent
created: 2026-12-13
updated: 2026-12-20
verified: -
effort: M
feature: -
related: [zip-sftp-passwords-real-keyboard-086-094, saved-password-code-frees-secrets-without-wiping-them]
depends-on: []
reason: merged into sftp-login-with-a-one-time-code to save runs - one run does the work of both; maintainer 2026-12-20
---

# Saved FTP and SFTP passwords: DPAPI by default and a stronger key derivation

## Problem

Without a Master Password, saved FTP, proxy and SFTP passwords are only scrambled with a published reversible table; with one, the key comes from PBKDF2-HMAC-SHA1 with 1000 iterations and nothing ties the data to the Windows account. Export Configuration writes them to any file. Security reviews flag reversible credential storage.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §6.2, §9 item 7.

`src/pwdmngr.cpp:67-126`; `PRIVACY.md:339-343`; `src/common/dep/crypt/fileenc.h:59`; `CM_EXPORTCONFIG` `src/mainwnd3.cpp:3721`; the Git Client already uses DPAPI (`src/plugins/gitclient/gccred.cpp:631`).

Analysis: [Codex](../../../analysis/2026_12_13/analysis_codex_sol_6_2_high_2026_12_13.md) SEC-11; [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-031

Verified at 1c165131 (2026-12-13): both findings confirmed (scramble-only by default,
`src/pwdmngr.cpp:73-183`; 1000 PBKDF2-SHA1 iterations, `src/common/dep/crypt/fileenc.h:59`). New
facts for the design:
1. `KEYING_ITERATIONS` is shared with ZIP AES (`src/plugins/zip/add.cpp`, `extract.cpp` call the
   same `AESInit`; WinZip AE requires 1000), so the vault needs its own KDF and a new blob
   signature (3 / 4), not a changed constant. The blobs are opaque to plug-ins: no ABI change.
2. The registry verifier (`pwdmngr.cpp:1128-1160`, salt + encrypted dummy + 10-byte MAC) lets
   anyone with a copy of the configuration test Master Password guesses offline.
3. The automatic settings backup before every import (`src/cfgimport.cpp:1100`) is a second
   exported copy of the password blobs, besides *Export Configuration*
   (`src/salamdr2.cpp:3049`).
4. `FillBufferWithRandomData` (`pwdmngr.cpp:41-63`) falls back to `rand()`; it should fail closed.
5. `Load` (`:1153-1157`) leaves an uninitialised verifier when the value is missing, which locks
   the user out; treat it as "no Master Password" or report it.
6. `IsPasswordSecure` (`:681-700`) only warns (at least 6 characters, 2 classes); decide whether a
   new scheme enforces a minimum.
`PRIVACY.md:78-80, 332-343` change in the same change.

## Expected

Newly saved passwords are protected with DPAPI (current user) as the base layer, the Master Password layer uses a modern KDF with a high iteration count, existing data is migrated on first unlock without loss, an exported configuration never contains decryptable passwords from the DPAPI layer, and `PRIVACY.md` describes the change in the same change.

## Notes

2026-12-20: confirmed by the fork comparison: without a Master Password the saved FTP and SFTP passwords are only obscured.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — extended from analysis:2026_12_13 (SEC-11, TC-SEC-031)
- 2026-12-13 — relations from analysis:2026_12_13
- 2026-12-13 — moved to Next
- 2026-12-20 — extended after the check of the fork comparison, 2026-12-20
- 2026-12-20 — moved to Rejected: merged into sftp-login-with-a-one-time-code to save runs - one run does the work of both; maintainer 2026-12-20
