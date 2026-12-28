---
title: SFTP cannot connect to a server that offers only ETM MACs
type: bug
status: in-progress
severity: 5
area: sftp
source: github#46
who: agent
created: 2026-12-28
updated: 2026-12-28
verified: 2026-12-28 bf01a7fff
effort: S
feature: 564
related: []
depends-on: []
reason: -
---

# SFTP cannot connect to a server that offers only ETM MACs

## Problem

A user whose SSH server is hardened to the encrypt-then-MAC (ETM) algorithms cannot connect with the SFTP plug-in at all: "SSH handshake
failed: Unable to exchange encryption keys". Nothing in the program helps, only a change of the server does. The message does not say what
the two sides disagree about; it is the same for a key exchange method, a host key type, a cipher and a MAC.

## Evidence

https://github.com/tandemcommander/tandemcommander/issues/46 - Tandem Commander 0.7.0, OpenSSH 9.9 offering only
`hmac-sha2-256-etm@openssh.com`, `hmac-sha2-512-etm@openssh.com`, `umac-128-etm@openssh.com`.

At f095282a (the sources of the plug-in and of libssh2 are the same at ea093a77):

- `src/plugins/sftp/session.cpp:1283`, `ApplyAlgorithmPreferences`: the plug-in offers only `hmac-sha2-256,hmac-sha2-512` (feature 024, CF-4;
  no decision against ETM is recorded). The vendored libssh2 has both SHA-2 ETM MACs (`src/common/dep/libssh2/src/mac.c`, `mac_methods`).
- It fails with chacha20-poly1305 too: libssh2 wants a common MAC for it (`_libssh2_mac_override` knows AES-GCM only), OpenSSH does not.
- `src/common/dep/libssh2/src/session.c:848` puts one text over every failed negotiation; `kex_agree_methods` in `kex.c` records none.

Measured on a copy (2026-12-28, client `hostile_packets.c`, the server of feature 538 taught ETM):

- the offer of the issue with today's list: refused with the reported text, with AES-CTR and with chacha20; with the two names added: connects;
- a server with all four MACs still agrees on `hmac-sha2-256` when the ETM names come last;
- 157 of 157 ETM rows, the existing suite 222 of 222 against an ordinary server and against servers with one ETM MAC only, also optimised
  without `assert`; paramiko 5.0.0: 18 of 18;
- negative control: against libssh2 as it was before feature 538 only 67 of the 157 rows pass and 16 crash - ETM is safe only with those fixes.

Not measured: a real OpenSSH, the plug-in itself inside the program.

## Expected

- The plug-in connects to an OpenSSH server with exactly the MACs of the issue, with AES-CTR and with chacha20-poly1305; listing, upload and
  download work, also when the keys are renewed during a transfer.
- A server that offers the ordinary MACs as well agrees on the same algorithms as in 0.7.0.
- A failed negotiation says which kind of algorithm the two sides have nothing in common for: key exchange, host key, cipher or MAC.
- The regression suite covers ETM: correct transfers, renewals between ETM, ordinary MACs and chacha20, strict key exchange, damaged packets.
- The change log names issue #46.

## Approach

1. `session.cpp`: add `hmac-sha2-256-etm@openssh.com,hmac-sha2-512-etm@openssh.com` **after** the two ordinary MACs. The client's order decides,
   so nothing changes for servers that work today. Terrapin does not decide the order: no CBC is offered and strict key exchange is on.
2. The message: a constant text per category set in `kex_agree_methods` (`kex.c`), kept by `session_startup` (`session.c`) instead of the
   general one. No text of the server is shown and no new UI string is needed (texts of libssh2 are English in every language today). A prototype
   was measured: the four categories are told apart, both suites pass. A new local patch: describe it in the `readme.txt` of the library.
3. In the same code: `fullpacket()` in `transport.c` ignores the result of `remote_mac->hash()`; when it fails (no memory), a packet with
   a MAC of zeros would be accepted. Refuse the packet (by reading; today's MACs too).
4. Tests: an ETM class and a choice of the MAC list in `src/plugins/sftp/test/hostile_packets_server.py`, the measured rows, and a mode that runs the
   whole suite with an ETM-only server. `hostile_packets.c` repeats the plug-in's lists by hand; a shared header keeps them the same.
5. Real OpenSSH: `specs/538-sftp-libssh2-fixes/probe/openssh538.py` with `MACs` as in the issue and with each ETM MAC alone, renewals, 50 MB,
   password and key. Needs Docker with the image `tandem-sftp-test`. Then one connection by the plug-in itself.

## Notes

Severity 5: a function does not work and the only workaround is on the server (`hmac-sha2-256` added to `MACs`) - one reporter, but the setting is
a usual hardening; GitHub labels: bug, ai backlog.

Out of scope, each needs real development: AES-GCM, ed25519 and curve25519 with Windows CNG; UMAC (not in libssh2). A server that allows nothing
else still fails afterwards, but with a message that says why. The library itself needs no update: 1.11.1 was the newest release on 2026-12-22 and the
fixes made after it are in the tree (feature 538).

The maintainer answered in the issue on 2026-12-28 (`issue.md`): the two ETM MACs come in the next version; AES-GCM "still has to be solved" -
it has no item of its own yet.

The analysis, the test rows, the prototype of the message and all results are on the maintainer's machine in `temp/issue46-sftp-etm/` (not in git;
start with `analyza.md`, in Czech). The scripts are a source for the tests, they do not run as they stand.

When libssh2 is replaced one day, the ETM rows have to run against the new version first.

## Log

- 2026-12-28 — created (source github#46)
- 2026-12-28 — fields and text set from the issue and the analysis of 2026-12-28
- 2026-12-28 — verified at ea093a77d: the MAC list in session.cpp and the libssh2 sources are unchanged since the measurement
- 2026-12-28 — moved to Next position 1
- 2026-12-28 — verified at bf01a7fff: reproduced at bf01a7fff: the client of the regression suite and real OpenSSH 9.6 with the MACs of the issue, AES-CTR and chacha20
- 2026-12-28 — run started, feature 564
