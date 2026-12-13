---
title: Saved FTP and SFTP passwords: DPAPI by default and a stronger key derivation
type: improvement
status: new
severity: 5
area: enterprise
source: manual
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: M
feature: -
related: [zip-sftp-passwords-real-keyboard-086-094]
depends-on: []
reason: -
---

# Saved FTP and SFTP passwords: DPAPI by default and a stronger key derivation

## Problem

Without a Master Password, saved FTP, proxy and SFTP passwords are only scrambled with a published reversible table; with one, the key comes from PBKDF2-HMAC-SHA1 with 1000 iterations and nothing ties the data to the Windows account. Export Configuration writes them to any file. Security reviews flag reversible credential storage.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §6.2, §9 item 7.

`src/pwdmngr.cpp:67-126`; `PRIVACY.md:339-343`; `src/common/dep/crypt/fileenc.h:59`; `CM_EXPORTCONFIG` `src/mainwnd3.cpp:3721`; the Git Client already uses DPAPI (`src/plugins/gitclient/gccred.cpp:631`).

## Expected

Newly saved passwords are protected with DPAPI (current user) as the base layer, the Master Password layer uses a modern KDF with a high iteration count, existing data is migrated on first unlock without loss, an exported configuration never contains decryptable passwords from the DPAPI layer, and `PRIVACY.md` describes the change in the same change.

## Log

- 2026-12-13 — created (source manual)
