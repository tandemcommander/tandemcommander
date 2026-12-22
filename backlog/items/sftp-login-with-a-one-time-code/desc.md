---
title: FTP and SFTP credentials: one-time codes, DPAPI and a stronger key derivation
type: feature
status: in-progress
severity: 5
area: sftp
source: manual
who: both
created: 2026-12-20
updated: 2026-12-22
verified: 2026-12-22 693b6baed
effort: L
feature: 531
related: [saved-password-code-frees-secrets-without-wiping-them, saved-passwords-dpapi-and-stronger-kdf, zip-sftp-passwords-real-keyboard-086-094]
depends-on: []
reason: -
---

# FTP and SFTP credentials: one-time codes, DPAPI and a stronger key derivation

## Problem

When a server asks additional questions at login, such as a one-time code, the plug-in answers each of
them with the saved password. Logging in with a second factor therefore always fails, and the password is
sent as the answer to a question that did not ask for it.

Merged from `saved-passwords-dpapi-and-stronger-kdf` (Saved FTP and SFTP passwords: DPAPI by default and a stronger key derivation):

Without a Master Password, saved FTP, proxy and SFTP passwords are only scrambled with a published reversible table; with one, the key comes from PBKDF2-HMAC-SHA1 with 1000 iterations and nothing ties the data to the Windows account. Export Configuration writes them to any file. Security reviews flag reversible credential storage.

## Evidence

By reading at f48b4167: `src/plugins/sftp/session.cpp`, the keyboard-interactive callback around line 85: it
ignores `prompts`, `name` and `instruction` and answers all prompts with `g_kbdPassword`. The copies
of the password it allocates are freed by the library without being wiped (reported by an outside review,
not checked).

Merged from `saved-passwords-dpapi-and-stronger-kdf` (Saved FTP and SFTP passwords: DPAPI by default and a stronger key derivation):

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

A single hidden prompt for the password is answered with the saved one, as today. Every other prompt is
shown to the user with the server's text, hidden when the server says so. Cancelling ends the login.
Nothing the user types there is saved, and copies of secrets are wiped.

Merged from `saved-passwords-dpapi-and-stronger-kdf` (Saved FTP and SFTP passwords: DPAPI by default and a stronger key derivation):

Newly saved passwords are protected with DPAPI (current user) as the base layer, the Master Password layer uses a modern KDF with a high iteration count, existing data is migrated on first unlock without loss, an exported configuration never contains decryptable passwords from the DPAPI layer, and `PRIVACY.md` describes the change in the same change.

## Decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20)
- Passwords saved from now on are protected with DPAPI (current user) by default; passwords saved before stay readable and are converted when they are next saved (2026-12-20)
- The Master Password gets a stronger key derivation; existing configurations keep working and are converted on the next save (2026-12-20)
- SFTP shows every keyboard-interactive prompt other than the password to the user (one-time codes, second factor); nothing typed there is saved (2026-12-20)
- `PRIVACY.md` is updated in the same change to say how saved passwords are protected (2026-12-20)

## Approach

The callback runs on the connection thread; the question must be asked in the window's thread. Reconnects
and transfers in the background need the same route. The server's text is foreign: show it as plain text
with a limited length.

## Notes

The person's part: a check against a real server with a second factor. Check whether `PRIVACY.md` needs a change.

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

Merged from `saved-passwords-dpapi-and-stronger-kdf` (Saved FTP and SFTP passwords: DPAPI by default and a stronger key derivation):

2026-12-20: confirmed by the fork comparison: without a Master Password the saved FTP and SFTP passwords are only obscured.

2026-12-20: the maintainer merged related items into this one to save runs; every *Expected* above, its own and the merged ones, is part of this item.

## Log

- 2026-12-20 — created (source manual)
- 2026-12-20 — moved to Next
- 2026-12-20 — Problem of saved-passwords-dpapi-and-stronger-kdf merged in
- 2026-12-20 — Evidence of saved-passwords-dpapi-and-stronger-kdf merged in
- 2026-12-20 — Expected of saved-passwords-dpapi-and-stronger-kdf merged in
- 2026-12-20 — Notes of saved-passwords-dpapi-and-stronger-kdf merged in
- 2026-12-20 — merged with saved-passwords-dpapi-and-stronger-kdf to save runs (maintainer 2026-12-20)
- 2026-12-20 — merge note
- 2026-12-20 — maintainer decisions 2026-12-20: never split, ten attempts, item answers
- 2026-12-22 — verified at 693b6baed: GUI probe on the build of HEAD: the saved password was sent as the answer to Verification code, logins with a second step failed 4 of 4; saved passwords still only scrambled (pwdmngr.cpp)
- 2026-12-22 — run started, feature 531
