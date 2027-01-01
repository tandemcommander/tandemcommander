---
title: SFTP: post-quantum key exchange (mlkem768x25519-sha256)
type: feature
status: rejected
severity: 4
area: sftp
source: manual
who: agent
created: 2027-01-01
updated: 2027-01-01
verified: -
effort: M
feature: -
related: []
depends-on: []
reason: replaced by sftp-replace-libssh2-with-libssh-and-post-quantum-exchange, which brings the post-quantum exchange with libssh; maintainer 2027-01-01
---

# SFTP: post-quantum key exchange (mlkem768x25519-sha256)

## Problem

Somebody who records an SFTP connection today could decrypt it once large quantum computers exist. OpenSSH therefore
prefers the hybrid key exchange `mlkem768x25519-sha256`, which stays safe if either ML-KEM or Curve25519 holds. The SFTP
plug-in does not know it and agrees on a classic exchange.

## Evidence

By reading at 7aba8553b and upstream, 2027-01-01:

- `src/plugins/sftp/sshalgs.h` offers only ECDH and Diffie-Hellman; libssh2 1.11.1, still the newest release, has no ML-KEM.
- libssh2's development branch has `mlkem768x25519-sha256`, `mlkem768nistp256-sha256` and `mlkem1024nistp384-sha384`, with
  OpenSSL 3.5 or newer only (`src/openssl.h`, `LIBSSH2_MLKEM`): commit 3ba252e2 (#1644) of 2026-04-03.
- OpenSSL 3.5.10 as built for the previous item contains ML-KEM-768 (measured: the algorithm is found at run time).
- Corrections after that commit: 24615d62, f6ddce0d, ae6697a8, 8c744ad0, 4f2692fd (the shared secret lost its leading zero
  bytes, so some connections failed), 9c731b2d, and for the nistp variants 6cf2e3da and b3c04ffb.

## Expected

- With a server that supports it, the plug-in agrees on `mlkem768x25519-sha256`; with any other server on the same exchange
  as before.
- A malformed, short or wrong answer of the server ends the connection with a message: no crash, hang or leak (new rows of
  `run_hostile_packets.cmd`), also when the keys are renewed during a transfer.
- 1,500 key exchanges in a row with a real OpenSSH server do not fail once (a lost leading zero shows about once in 256).
- `CHANGELOG.md` and `README.md` name it, without promising more than the exchange gives.

## Decisions

- Done after the SFTP plug-in is built with OpenSSL, as an item of its own (2027-01-01)

## Approach

1. Look at the libssh2 releases first. If one contains ML-KEM, moving to it may be better than porting: then our local patches
   are compared with it as `src/common/dep/libssh2/readme.txt` says.
2. Otherwise port 3ba252e2 and its corrections into our copy, only `mlkem768x25519-sha256`: it is what OpenSSH prefers, and
   each further variant is more code that reads a server's data.
3. Put it first in the key exchange list of `sshalgs.h`.
4. Test with OpenSSH 9.9 or newer in Docker.

## Notes

- It protects the secrecy of recorded connections, not the login: host keys and user keys stay classic signatures.
- `sntrup761x25519-sha512`, which older OpenSSH versions prefer, is not in libssh2 and not wanted here.
- The first message grows by about 1.2 KB; not measured with slow servers.
- The item `sftp-key-exchange-soak-1500-connections` runs the same kind of soak test; the two can share the script.
- Severity 4: no function is missing today; the risk lies in the future.

## Log

- 2027-01-01 — created (source manual)
- 2027-01-01 — maintainer decisions of 2027-01-01 recorded
- 2027-01-01 — moved to Next position 3
- 2027-01-01 — dependency sftp-with-openssl-ed25519-curve25519-and-aes-gcm done in feature 572
- 2027-01-01 — moved to Rejected: replaced by sftp-replace-libssh2-with-libssh-and-post-quantum-exchange, which brings the post-quantum exchange with libssh; maintainer 2027-01-01
- 2027-01-01 — related item sftp-key-exchange-soak-1500-connections closed: fixed by feature 573: 1,504 connections in a row without a failure; maintainer 2027-01-01
