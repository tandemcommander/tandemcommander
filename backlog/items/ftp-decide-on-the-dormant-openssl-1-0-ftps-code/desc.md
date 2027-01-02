---
title: FTP: encrypted connections (FTPS) with the current OpenSSL
type: feature
status: open
severity: 5
area: ftp
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2027-01-02
verified: -
effort: L
feature: -
related: []
depends-on: []
reason: -
---

# FTP: encrypted connections (FTPS) with the current OpenSSL

## Problem

The FTP plug-in connects only without encryption: the user name, the password and the files travel as readable text. Many web hosts and NAS boxes offer FTPS and no SFTP, so their users have no safe way to connect with Tandem Commander.

The plug-in still holds the FTPS code of Salamander (explicit FTPS: `AUTH TLS`, `PBSZ 0`, `PROT P`), written for OpenSSL 1.0.1c. It loads `utils/libeay32.dll` and `utils/ssleay32.dll`, which nothing ships, so it can never work. The bookmark dialog offers both encryption check boxes all the same, and the error message says that the missing libraries are part of the installation, which is not true. With such DLLs supplied by hand the old code would allow SSLv3 and TLS 1.0 and has the defects listed in *Evidence*.

## Evidence

Analysis: [Codex](../../../analysis/2026_12_13/analysis_codex_sol_6_2_high_2026_12_13.md) SEC-21; [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-023

Verified at 1c165131 by reading: `src/plugins/ftp/ssl.cpp:773-790` `InitSSL`, `:807`, `:834-845`, `:482-486`, `:560`, `:222/257-264`; `datacon1.cpp:127-130`; `openssl/opensslv.h:28` (1.0.1c headers); `PRIVACY.md:476`. Defects found there: SSLv3 / TLS 1.0 allowed, the random generator seeded with `GetTickCount`, a NULL peer certificate dereferenced, the host name checked against an uninitialised buffer on the data channel, a deliberate NULL write. No `libeay32` / `ssleay32` in `setup/` or the build. The analysis's claim of a conflict with `PRIVACY.md` is not reproduced.

Read again at 165bf7b64 (2027-01-02), not run:

- `src/plugins/ftp/ssl.cpp`: `InitSSL` ~780, `CSocket::EncryptSocket` ~468, `CheckCertificate` ~233, `SSLtoWS2Error` ~881, `SSLThreadLocalCleanup` ~762, `FreeSSL` ~714. The certificate is judged by Windows (`CertGetCertificateChain`, `CertVerifyCertificateChainPolicy`, `CertVerifyRevocation`), not by OpenSSL.
- The OpenSSL interface is also called directly (`SSLLib.SSL_read`, `SSL_write`, `SSL_pending`, `SSL_get_error`, `SSL_shutdown`, `SSL_free`) in `ctrlcon2.cpp`, `datacon1.cpp`, `datacon2.cpp`, `operats3.cpp` and `sockets.cpp`.
- `EncryptSocket` already offers the session of the control connection for a data connection (`SSL_get1_session`, `SSL_set_session`, `ReuseSSLSession`).
- The vendored OpenSSL 3.5.10 (`src/common/dep/openssl`, features 572 and 573) is `libcrypto` only: `SWITCHES` in `tools/openssl/import_openssl.py` hold `no-tls`, `no-dtls`, `no-sock`, `no-ocsp`, `no-chacha`, `no-poly1305` and more; `ssl/` holds two source files. It is linked statically into `sftp.spl`.
- `IDS_SSL_ERR_OPENSSLNOTFOUND` (`src/plugins/ftp/lang/lang.rc2` ~888) says that the two DLLs are part of the installation. `PRIVACY.md` (*FTP*) says that FTPS is not available.

## Expected

- A bookmark with *Encrypt control connection* connects by explicit FTPS (`AUTH TLS`); with *Encrypt data connections* listings and transfers are encrypted too (`PROT P`). Listing, download, upload, resume, operations with several connections and keep-alive work, in passive and active mode.
- Only TLS 1.2 and TLS 1.3 are used; a server that offers only older versions is refused with a clear message.
- The certificate and the host name are checked on the control connection and on every data connection, by the certificate store of Windows. A certificate that does not pass is shown to the user, who decides; no certificate at all is an error, never a crash.
- A server that wants the TLS session of the control connection reused for data (vsftpd `require_ssl_reuse`, ProFTPD, FileZilla Server) works, also with TLS 1.3.
- When encryption is asked for and cannot be had, nothing is sent unencrypted: no user name, no password, no data.
- A data connection that ends without the TLS closing message is not taken for a complete file without notice.
- No DLL is shipped or loaded for it: the loader of `libeay32.dll` / `ssleay32.dll` and the headers of 1.0.1c are gone, and so are the texts about them. The plug-in unloads cleanly.
- SFTP works as before (its tests pass with the newly imported library).
- `PRIVACY.md`, the SBOM, the third-party notices and the changelog say what is true.

## Decisions

- Option B: FTPS is rebuilt on the current OpenSSL 3.5 that the SFTP plug-in already uses (TLS 1.2 and 1.3, linked statically), not on Schannel and not removed - the plug-in is written for the OpenSSL interface and OpenSSL controls the reuse of the TLS session for data connections (2027-01-02)

## Approach

Agreed direction: OpenSSL 3.5, the version already vendored for SFTP, with `libssl` added and linked statically into `ftp.spl`.

1. `tools/openssl/import_openssl.py`: switch TLS on (TLS 1.2 and 1.3 only; `no-ssl3`, `no-tls1`, `no-tls1_1` stay), read every other switch again (`no-sock` against `SSL_set_fd` or a BIO of our own, ChaCha20-Poly1305 for TLS). Decide and record whether one configuration serves both plug-ins or `libssl` is a project of its own; what SFTP links should not grow without need. Import again, never edit the tree by hand.
2. `ssl.cpp`: direct calls instead of the table of loaded symbols; no locking callbacks and no seeding of our own (OpenSSL 3 needs neither); server name indication set; the five defects of *Evidence* repaired.
3. Cleaning as the SFTP plug-in does it: `OPENSSL_thread_stop()` at the end of each thread that used it, `OPENSSL_cleanup()` before the plug-in goes (rules in `src/common/dep/openssl/readme.txt`).
4. Measure the reuse of the session in TLS 1.3 early: there the session comes with a ticket after the handshake, so the one to offer may not exist yet at the first data connection.
5. Test servers in containers (vsftpd and ProFTPD, with and without required reuse; TLS 1.2 only; TLS 1.3 only; an expired, a self-signed and a wrong-name certificate), FileZilla Server if it can be run without changing the maintainer's computer.

## Notes

Severity 5: a wanted function does not work; the workaround is SFTP, where the server has it, else unencrypted FTP.

Why not Schannel, which option B below named: the plug-in is written for the OpenSSL interface in six source files, and OpenSSL lets the program name the session to reuse, which Schannel does not offer directly. The price: fixes of security in TLS come with our releases, not with Windows Update. OpenSSL 3.5 is followed for SFTP anyway and is supported until 2030-04-08.

Out of scope unless the maintainer says otherwise: implicit FTPS (port 990); no code for it was found in the plug-in. FTPS through an HTTP or SOCKS proxy: the old code has the order of steps for it, not verified.

Standing rules that apply: `PRIVACY.md` in the same change, `tools/sbom/components.json`, `doc/third_party.txt`, `architecture/04-dependencies.md`, `tools/check_dll_loads.py`, the `.slt` refresh for changed texts, and after a new import the tests named in `src/common/dep/openssl/readme.txt`.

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
- 2027-01-02 — edited Problem
- 2027-01-02 — edited Evidence
- 2027-01-02 — edited Expected
- 2027-01-02 — edited Approach
- 2027-01-02 — edited Notes
- 2027-01-02 — maintainer decision 2027-01-02: option B - FTPS is rebuilt on the current OpenSSL 3.5 that the SFTP plug-in already uses (TLS 1.2 and 1.3, linked statically), not on Schannel and not removed - the plug-in is written for the OpenSSL interface and OpenSSL controls the reuse of the TLS session for data connections
- 2027-01-02 — set type=feature, who=agent
- 2027-01-02 — fields set after the decision of 2027-01-02
