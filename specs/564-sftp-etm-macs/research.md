# Research: SFTP and ETM MACs

## R1 The cause

`ApplyAlgorithmPreferences` (`session.cpp`) offers `hmac-sha2-256,hmac-sha2-512` (feature 024, CF-4: no weak algorithm; nothing recorded against ETM). `kex_agree_mac` finds
nothing in common. `_libssh2_mac_override` knows AES-GCM only, so chacha20-poly1305 needs a common MAC too; OpenSSH reports `MAC: <implicit>` for it and agrees.

- **Decision**: two names more, at the end. **Rationale**: the order of the client decides (RFC 4253, 7.1), so a server that has an ordinary MAC agrees on the same as before. Terrapin
  (CVE-2023-48795) needs chacha20-poly1305 or CBC with ETM; no CBC is offered and strict key exchange is on, so it does not decide the order.
- **Alternatives**: ETM first, as OpenSSH does - every AES-CTR connection of today would change; an override for chacha20-poly1305 - see the spec.

## R2 One place for the lists

`hostile_packets.c` repeats the lists by hand. **Decision**: `sshalgs.h` with a `static` function in C that both compile. The test client can then set the MACs of 0.7.0 on purpose (option
`macs=`), to show the defect.

## R3 The reason of a failed negotiation

- `kex_agree_methods` knows it, but returns -1 only; `session_startup` writes one text over everything.
- **Decision**: `kex_agree_methods` records code and text; `_libssh2_kex_exchange` makes sure that `LIBSSH2_ERROR_KEX_FAILURE` never leaves without a text (a damaged list gets the general
  one); `session_startup` keeps the text of that code. `exchange_keys` failures leave as `LIBSSH2_ERROR_KEY_EXCHANGE_FAILURE` (-8) and `kexinit` failures as -1: both keep the general text.
- `kex_agree_kex_hostkey` looks for a pair of key exchange and host key. It returns -2 when a key exchange method was common and only the host key was not. The prototype of the analysis
  called `kex_agree_hostkey` once more to find out, which leaves `session->hostkey` set after a failure - not taken over.
- **Alternatives**: `libssh2_session_methods()` after the failure - the methods of a failed negotiation are not in it, the server's list is freed; showing the server's list - foreign text.

## R4 A MAC that cannot be computed

`fullpacket()` ignores the result of `hash()`; the buffer it compares with was filled with zeros, so a packet with a MAC of zeros passes. The computation fails when `malloc` in
`_libssh2_wincng_hash_init` fails. **Decision**: `LIBSSH2_ERROR_MAC_FAILURE`, as the sending side does, the payload is freed. **Test**: the hook of the debug heap refuses exactly one block of
the size of the HMAC object after a packet has arrived; the server signs its answer with zeros.

## R5 A renewal that fails at once

`_libssh2_packet_add` ends with `return 0` after any error of the renewal but EAGAIN; when the renewal was interrupted by EAGAIN before, the same error is returned by the redirection at the
start of `_libssh2_transport_read`. **Decision**: return it always. The session cannot go on in either case: the server waits for the key exchange and accepts nothing else.

## R6 Tests

- The test server negotiates as RFC 4253 says (the first name of the client that the server has), so a row can also check what was agreed.
- A cipher in a row may carry its MACs (`aes256-ctr|hmac-sha2-256-etm@openssh.com`); without them the MACs of the run (`--macs`) are used, which gives the mode of FR-008.
- Real OpenSSH: 9.6 in the existing image; the issue is about 9.9, so a small container of another distribution is tried as well.
- The plug-in in the program: the portable edition has its own configuration (feature 428), so the probe neither shares the registry key nor meets the maintainer's running copy (method of
  feature 550).
