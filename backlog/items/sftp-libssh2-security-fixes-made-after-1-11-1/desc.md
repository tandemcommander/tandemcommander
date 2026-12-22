---
title: SFTP: take over libssh2's security fixes made after 1.11.1
type: bug
status: new
severity: 7
area: sftp
source: measure:532
who: agent
created: 2026-12-22
updated: 2026-12-22
verified: -
effort: M
feature: -
related: []
depends-on: []
reason: -
---

# SFTP: take over libssh2's security fixes made after 1.11.1

## Problem

The bundled libssh2 is 1.11.1, the newest release (October 2024). Its development branch holds about twenty later security fixes (GitHub advisories) that no release contains yet. At least one of them concerns a fault a server can trigger with the algorithms the SFTP plug-in offers: with the first offered cipher, `chacha20-poly1305@openssh.com`, a packet whose length field says 1 to 3 makes the library move almost the whole address space and the program crashes. The packets of the login already go through that code, before the user is asked about the server's key.

## Evidence

By reading at the head of feature 532 (not reproduced). `src/common/dep/libssh2/src/crypt.c`, `crypt_encrypt_chacha20_poly_buffer`: `memmove(buf, buf + 4, buf_len - 4)` without a lower limit of `buf_len`; `transport.c`, `_libssh2_transport_read` refuses only a length below 1; `src/plugins/sftp/session.cpp`, `ApplyAlgorithmPreferences` puts that cipher first. Upstream commits after the tag `libssh2-1.11.1` (list: `git log libssh2-1.11.1..HEAD --grep=GHSA` in a clone):

- 15257c08 (GHSA-x4g5-mgfc-cxvv) the short chacha20-poly1305 packet above;
- 9438f90a (GHSA-2q3j-q544-xxp7) an endless loop when the channel ends inside an SFTP packet;
- b5c37a91 (GHSA-4q73-hh48-fmr8) a zero packet size of the server, a busy loop;
- 0a17ea04 (GHSA-53q9-wmqr-fh7c) and 83072b0e the `exit-signal` / channel request parsing;
- b9254798 a double free after a failed write in `sftp_mkdir`;
- ce2a7b80 a read past the reply in `session_startup`; e3379a5c the size of a folder listing reply;
- 7f28c290 (GHSA-m9rg-h9jv-9gvh) the Diffie-Hellman public value is not checked in the Windows backend;
- 5d27ee28 (GHSA-vc97-vgww-qggv) the key file's KDF rounds have no limit;
- 42e33d81 (GHSA-6c79-444r-wx26) and 70864b47 (GHSA-949f-w9qj-9q6h) overflow with encrypt-then-MAC: not reachable today, the plug-in offers no `-etm` MAC.

## Expected

Every upstream security fix after 1.11.1 that concerns code compiled into the SFTP plug-in is either in the vendored copy as a recorded local patch (`readme.txt`, with the upstream commit) or listed there as not reachable with the reason; the short-packet case and the ones a test server can produce have a regression next to `run_hostile_open.cmd`. When a newer libssh2 release exists by then, that release is vendored instead and the patches it contains are dropped.

## Log

- 2026-12-22 — created (source measure:532)
