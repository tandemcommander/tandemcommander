---
title: FTP: decide whether to remove the dormant OpenSSL 1.0 FTPS code or rebuild FTPS
type: decision
status: open
severity: 2
area: ftp
source: analysis:2026_12_13
who: person
created: 2026-12-13
updated: 2026-12-28
verified: -
effort: ?
feature: -
related: []
depends-on: []
reason: -
---

# FTP: decide whether to remove the dormant OpenSSL 1.0 FTPS code or rebuild FTPS

## Problem

`ftp.spl` still contains an FTPS layer for OpenSSL 1.0.1c that loads `utils\libeay32.dll` and
`ssleay32.dll` from the install folder. Nothing ships them, so FTPS is unavailable, as `PRIVACY.md`
says. If someone supplies such DLLs, the code allows SSLv3 / TLS 1.0, seeds its random generator
with `GetTickCount`, dereferences a NULL peer certificate, checks the host name against an
uninitialised buffer on the data channel and has a deliberate NULL write.

## Evidence

Analysis: [Codex](../../../analysis/2026_12_13/analysis_codex_sol_6_2_high_2026_12_13.md) SEC-21; [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-023

Verified at 1c165131 by reading: `src/plugins/ftp/ssl.cpp:773-790` `InitSSL`, `:807`, `:834-845`,
`:482-486`, `:560`, `:222/257-264`; `datacon1.cpp:127-130`; `openssl/opensslv.h:28` (1.0.1c
headers); `PRIVACY.md:476`. No `libeay32` / `ssleay32` in `setup/` or the build. The analysis's
claim of a conflict with `PRIVACY.md` is not reproduced.

## Expected

The maintainer chooses; until then nothing in the shipped build changes.

## Question

Should the dormant FTPS code be removed, or should FTPS be rebuilt on a supported TLS stack?

## Options

- **A - remove** the loader and the FTPS paths of the UI (string changes need the `.slt` refresh);
  the code that would load old OpenSSL DLLs is gone.
- **B - rebuild FTPS** on Schannel with TLS 1.2+, certificate and host-name checks on both
  channels; a feature of its own, with `PRIVACY.md` updated.
- **C - keep as is**: dormant and unreachable without the DLLs; recorded as accepted.

## Recommendation

A, unless FTPS is wanted soon (then B). Severity 2: the code is not shipped in a working form.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Decisions for the maintainer
- 2026-12-25 — sbom-and-vendored-cve-check-per-release was merged into dll-search-order-hardening
- 2026-12-28 — related item dll-search-order-hardening done in feature 560
