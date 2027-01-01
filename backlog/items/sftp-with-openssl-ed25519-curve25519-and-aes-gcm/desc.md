---
title: SFTP: Ed25519 keys and servers, Curve25519 and AES-GCM, by building with OpenSSL
type: feature
status: in-progress
severity: 6
area: sftp
source: manual
who: agent
created: 2027-01-01
updated: 2027-01-01
verified: 2027-01-01 8bb3221e7
effort: L
feature: 572
related: [ftp-decide-on-the-dormant-openssl-1-0-ftps-code, sftp-session-leak-after-partial-send-or-disconnect]
depends-on: []
reason: -
---

# SFTP: Ed25519 keys and servers, Curve25519 and AES-GCM, by building with OpenSSL

## Problem

The SFTP plug-in cannot connect to a server whose only host key is Ed25519, cannot log in with an Ed25519 key - the type
`ssh-keygen` makes by default today - and does not know Curve25519 or AES-GCM, so a server hardened to these is out of
reach. PKCS#8 keys ("BEGIN PRIVATE KEY") and ECDSA keys in the classic PEM form are refused too. The reason is the Windows
CNG backend of libssh2, which has none of it.

An RSA key also logs in with a SHA-1 signature (`ssh-rsa`) whenever the server does not announce the algorithms it
accepts, although the plug-in's algorithm list is meant to keep SHA-1 out.

## Evidence

Measured at 7aba8553b (2027-01-01) with our vendored libssh2 1.11.1 (all local patches), compiled once as today
(`LIBSSH2_WINCNG`) and once with `LIBSSH2_OPENSSL` against a static OpenSSL 3.5.10 built for the test; local paramiko 5.0
server, `libssh2_userauth_publickey_frommemory` as in `CSFTPSession::AuthenticateSteps`.

| | CNG (today) | OpenSSL |
|---|---|---|
| server with an Ed25519 host key only | "The server offers no host key type this program supports" | connected |
| Curve25519 exchange / AES-256-GCM | not available | agreed |
| key: Ed25519, OpenSSH file, without and with a passphrase | refused | logged in |
| key: PKCS#8, RSA without and with a passphrase, Ed25519, ECDSA | refused | logged in |
| key: ECDSA, classic PEM | "Unable to parse", though `KeyFormatSupported` (`keyload.cpp`) lets it through | logged in |
| key: RSA (PEM, OpenSSH), ECDSA (OpenSSH) | logged in | logged in |

**SHA-1.** With a server that sends no `server-sig-algs` the client signs with `ssh-rsa` in both builds.
`LIBSSH2_METHOD_SIGN_ALGO` does not help: `_libssh2_key_sign_algorithm` (`userauth.c:1408`) returns before it reads it.

**Our hostile-server suite on the OpenSSL build** (`run_hostile_packets.cmd`, 454 rows; feature 564 recorded 454 of 454 with CNG):
440 pass, 14 fail; with `hmac-sha2-256-etm` only, 217 of 222.

| Rows | Cause |
|---|---|
| `good-key-ecdsa`, `renewal-no-mac-in-login`: **crash** | `openssl.c:2984` releases memory of the session's allocator with `OPENSSL_clear_free` (by reading; cause not confirmed in a debugger). The plug-in has its own allocator (`WipingAlloc`, `session.cpp:86`), so every login with an ECDSA key would be hit; the table above used the default allocator and did not show it. Upstream 3186a1a7 |
| `key-der-zeros`: **crash** | `write_bn` under `gen_publickey_from_rsa` reads past its buffer for an RSA key with zero numbers (call stack from cdb) |
| `dh-f-1`, `dh-f-p-plus-1`, `gex-f-1` | the server's Diffie-Hellman value is not checked; upstream fcf83078 |
| 8 rows `no-memory-for-mac-*`, `no-memory-for-own-mac-*` | the test's own hook looks for the memory size of a CNG object (`hostile_packets.c:387-408`) and needs an OpenSSL form |

**Size and speed.** A release test program grows by 3.65 MB with assembler code and 2.4 MB without; `sftp.spl` has 550 KB
today. AES-256-GCM: 5,200 MB/s with assembler, 148 MB/s without; AES-256-CTR: 9,100 and 246 MB/s.

**Build.** About 850 C files (13 MB), 34 assembler files, 47 generated files. OpenSSL's Configure needs Perl. Its target
`VC-WIN64A-masm` built with the `ml64` of Visual Studio, without NASM, and is as fast; OpenSSL's documents call NASM "the
only supported assembler". The two libraries of a test built side by side in 105 s on 16 threads.

## Expected

- Every row of the first table works in the plug-in, and the error texts that say "only RSA and ECDSA" or refuse PKCS#8 are
  right again in all 11 languages. PuTTY `.ppk` and security-key files (`sk-*`) are still refused with a clear text.
- **No server already trusted is reported as changed.** `CSFTPHostKeyList::Match` keeps one key per host and port and takes
  any other key for a changed one, so the host key types of today stay in front of `ssh-ed25519` in the offer. Tested
  with a server that has RSA, ECDSA and Ed25519 keys and an entry stored by 0.8.0.
- An RSA key never signs with SHA-1. When the server announces nothing, `rsa-sha2-512` or `rsa-sha2-256` is used; a server
  that can do only SHA-1 refuses the login and the message says why.
- What the plug-in does not offer today stays out: CBC, 3DES, RC4, MD5, SHA-1 MACs, DSA, group 1.
- OpenSSL is linked into `sftp.spl`; no new DLL. It reads no configuration file, environment variable or module folder and
  never asks for a passphrase on a console.
- A clean checkout builds with Visual Studio 2022 and Python as today, also on GitHub - no Perl, no NASM.
- All rows of `run_hostile_packets.cmd` pass in its three runs, also `run_hostile_open.cmd`, `run_keyauth.cmd` and the
  OpenSSH probe of feature 564, with new rows for Ed25519, Curve25519, AES-GCM and the SHA-1 rule. No leak in Debug.
- `check_binary_hardening.py` passes for `sftp.spl`.
- OpenSSL is in `tools/sbom/components.json`, `doc/third_party.txt` and the licence texts, and the CVE check knows it.

## Decisions

- The SFTP plug-in is built with OpenSSL instead of Windows CNG; no comparison of other ways is wanted (2027-01-01)
- OpenSSL 3.5, the long-term support line, linked statically into `sftp.spl` - support until April 2030, no new DLL (2027-01-01)
- The sources generated by OpenSSL's Configure are stored in the repository and built by our MSBuild - nobody who builds
  the program needs Perl or NASM (2027-01-01)
- The SHA-1 signature of RSA user keys goes away in the same change (2027-01-01)
- Post-quantum key exchange is an item of its own, after this one (2027-01-01)

## Approach

1. **Libssh2 first, with our tests.** Go through the upstream commits to `openssl.c` after 1.11.1 (160 up to 2027-01-01) as
   feature 538 did for the rest; `specs/538-sftp-libssh2-fixes/research.md` left them out as "another crypto backend". Surely
   needed: 3186a1a7, fcf83078, 7582420d, 2192c2ed, d5149ca3, 8aeee000 (allocators), a2ed82d4 (AES-GCM out of bounds,
   CVE-2026-66033), 95375dc0, 698ff902, 9e26c685, 1f95cd64, 34b45a08, d70c148c, 8460d440, 1d98e9be, 40b1d803. Look at the
   release list again: a libssh2 release newer than 1.11.1 may contain them.
2. **OpenSSL project.** A static library project with the newest 3.5.x, its SHA-256 recorded, and a script that makes the
   generated files again. Start from the test's switches: `no-shared no-module no-engine no-apps no-tests no-tls no-dtls
   no-quic no-legacy no-autoload-config no-ui-console no-sock no-http no-comp` and the unused ciphers off. Keep ML-KEM for the
   next item. Keep the assembler code: besides the speed, AES in plain C is not constant-time. The project needs the
   switches of the other binaries (`/guard:cf`, `/Qspectre`, CET); check how the assembler files behave with them.
3. **Life in a plug-in.** Linked statically, OpenSSL is not told when a thread ends: its manual asks for
   `OPENSSL_thread_stop()` in each thread (the connect worker, the operation threads). Unloading `sftp.spl` must leave nothing
   registered in the process, and the Debug leak report must stay empty.
4. **Keys.** `keyload.cpp` / `keyload.h`, the harness rows that expect the refusals, and the texts `IDS_ERR_KEYTYPEUNSUP`,
   `IDS_ERR_KEYPKCS8`. An encrypted PKCS#8 key must lead to the passphrase question (feature 051's path).
5. **Lists** in `sshalgs.h`: Curve25519 in front of the key exchanges, AES-GCM beside chacha20-poly1305, `ssh-ed25519` last.
6. **Local patches.** Those in `wincng.c` are not compiled any more; say in `readme.txt` which ones are still needed.
7. **Records.** `tools/build_vendored_notices.py` (leaves `openssl.c` out today), `check_vendored_versions.py`, the SBOM
   (the verdict on CVE-2026-66033 says "built with Windows CNG"), `architecture/04` and `12`, `README.md`, `CHANGELOG.md`;
   read the SFTP parts of `PRIVACY.md` again.

## Notes

- From now on a security fix of OpenSSL in a part we use means a release of ours; `vulnerabilities.yml` reports it.
- `src/plugins/ftp/openssl` holds headers of OpenSSL 1.0.1c for the dormant FTPS code: keep the two apart (decision item
  `ftp-decide-on-the-dormant-openssl-1-0-ftps-code`).
- FIPS: a customer who asks for the validated cryptography of Windows loses it in SFTP; one line for the administrator guide.
- Real OpenSSH servers need Docker on the machine; it was not running when this was measured, so only paramiko was used.
- Not wanted here: ssh-agent, `.ppk`, `known_hosts`, certificates, compression.
- The OpenSSL download page named 3.5.10 of 2026-12-01 as the newest 3.5 on 2027-01-01.
- Severity 6: whole servers and the usual key type do not work; the workaround is another key or another program.

## Log

- 2027-01-01 — created (source manual)
- 2027-01-01 — maintainer decisions of 2027-01-01 recorded
- 2027-01-01 — moved to Next position 2
- 2027-01-01 — dependency distribute-the-packages-under-the-gpl-version-3 done in feature 571
- 2027-01-01 — verified at 8bb3221e7: matrix572.py against paramiko 5.0 with the CNG client of HEAD 8bb3221e7: 12 of 32 rows - Ed25519 host and keys, Curve25519, AES-GCM, PKCS#8, classic ECDSA refused
- 2027-01-01 — run started, feature 572
