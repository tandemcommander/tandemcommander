---
title: Saved-password code frees plain and scrambled secrets without wiping them
type: tech-debt
status: open
severity: 3
area: privacy-security
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: S
feature: -
related: [saved-passwords-dpapi-and-stronger-kdf]
depends-on: []
reason: -
---

# Saved-password code frees plain and scrambled secrets without wiping them

## Problem

The plain Master Password is freed without wiping (destructor, `SetMasterPassword`), the scrambled
(reversible) password is freed without wiping in `EncryptPassword`, AES contexts and PBKDF2-derived
keys stay on the stack, the FTP plug-in clears passwords with plain `memset`, which the optimizer
may drop, and the HTTP-proxy login builds its secret in stack buffers that are never wiped. Leftover
copies can reach the page file, the hibernation file or the memory excerpts of a crash report.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-032 (including the HTTP-proxy remainder); [Codex](../../../analysis/2026_12_13/analysis_codex_sol_6_2_high_2026_12_13.md) SEC-11 (its note on the Master
Password in ordinary memory)

Verified at 1c165131 by reading:
- `src/pwdmngr.cpp:667-679` `~CPasswordManager`, `:902-905` `SetMasterPassword`, `:755`
  `EncryptPassword`; plain `memset` before `free` at `:130`, `:180`, `:819`, `:841`, `:851`.
- `src/common/dep/crypt/fileenc.c:73-115` `fcrypt_init` (`kbuf`), `pwd2key.c` `derive_key`.
- FTP: `ctrlcon1.cpp:116,371`, `dialogs1.cpp:1068,1847,1881,1947,1950`,
  `dialogs8.cpp:1690,1811,1814,2242`, `fs2.cpp:533-734`, `fs5.cpp:786-1053`, `ftp.cpp:1186`;
  `sockets.cpp:1283-1302` `HTTP11SendRequest` (`login`, `loginInBase64`, `passwordPart`, `buf`).
- Not defects: both proxy headers go to the same proxy; the login buffer cannot overflow (at most
  401 bytes).

## Expected

Every buffer that held a plain, scrambled or derived secret is cleared with `SecureZeroMemory`
before it is freed or leaves scope (core, crypt wrapper, FTP, SFTP); optionally the cached Master
Password is kept under `CryptProtectMemory`; a code check against new plain `memset` on secrets.

## Notes

Defence in depth only: any process of the same user can read the process memory anyway, and FTP
keeps the plain password for the whole session for reconnects. Whether MSVC /O2 /GL removes any of
these `memset` calls is not measured; `SecureZeroMemory` is the documented route either way. Can be
done in the same change as the related DPAPI item.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
