---
title: SFTP: libssh2 security fixes after 1.11.1; a hostile server crashes or over-reads
type: bug
status: in-progress
severity: 8
area: sftp
source: measure:532
who: agent
created: 2026-12-22
updated: 2026-12-23
verified: 2026-12-23 4d013390c
effort: L
feature: 538
related: [sftp-link-length-of-the-reply-is-not-checked, sftp-open-handles-of-lost-connection-leak]
depends-on: []
reason: -
---

# SFTP: libssh2 security fixes after 1.11.1; a hostile server crashes or over-reads

## Problem

The bundled libssh2 is 1.11.1, the newest release (October 2024). Its development branch holds some dozens of later fixes of memory faults, about twenty of them with a GitHub advisory, that no release contains yet. At least two concern faults that a server can trigger with the algorithms the SFTP plug-in offers, both with the first offered cipher, `chacha20-poly1305@openssh.com`: a packet whose length field is close to 4 GB passes the size check, because the sum wraps around in 32 bits, and a packet whose length field says 1 to 3 is decrypted with a negative size. Either makes the library move almost 4 GB or more over a tiny block, and the program crashes. The packets of the login already go through that code, before the user is asked about the server's key.

Merged from `sftp-link-length-of-the-reply-is-not-checked` (SFTP: a hostile server makes the program read past a reply when it resolves a link):

When the SFTP plug-in resolves a symbolic link (or a real path), the server answers with the length of the text and the text. The library believes the length: a server that sends a short reply with a larger length makes the program read memory behind the reply. The bytes read become the link's target shown to the user, or the program crashes. Only a hostile or broken server does it.

## Evidence

By reading at the head of feature 532 (not reproduced against a server).

The large length: `src/common/dep/libssh2/src/transport.c`, `_libssh2_transport_read`, the path of ciphers that need the full packet: only a length below 1 is refused, and `p->packet_length + mac_len + auth_len` is a 32-bit sum. The arithmetic compiled by the review of 532: length 0xFFFFFFF0 gives `total_num` 4, 0xFFFFFFFF gives 19, both accepted; then `fullpacket()` moves `packet_length - 1` bytes. Upstream 97acf3df refuses a length above `LIBSSH2_PACKET_MAXPAYLOAD`; it names no advisory.

The short length: `src/common/dep/libssh2/src/crypt.c`, `crypt_encrypt_chacha20_poly_buffer`: `memmove(buf, buf + 4, buf_len - 4)` without a lower limit of `buf_len`; `transport.c`, `_libssh2_transport_read` refuses only a length below 1; `src/plugins/sftp/session.cpp`, `ApplyAlgorithmPreferences` puts that cipher first. Upstream commits after the tag `libssh2-1.11.1`. Read the whole list (`git log libssh2-1.11.1..HEAD -- src` in a clone): searching for `GHSA` misses the first one and others.

- 97acf3df the large length above - the first to take over;
- 15257c08 (GHSA-x4g5-mgfc-cxvv) the short chacha20-poly1305 packet above;
- 9438f90a (GHSA-2q3j-q544-xxp7) an endless loop when the channel ends inside an SFTP packet;
- b5c37a91 (GHSA-4q73-hh48-fmr8) a zero packet size of the server, a busy loop;
- 0a17ea04 (GHSA-53q9-wmqr-fh7c) a memory leak on repeated `exit-signal` packets; 83072b0e the channel request parsing;
- b9254798 a double free after a failed write in `sftp_mkdir`;
- ce2a7b80 a read past the reply in `session_startup`; e3379a5c the size of a folder listing reply;
- 7f28c290 (GHSA-m9rg-h9jv-9gvh) the Diffie-Hellman public value is not checked in the Windows backend;
- 5d27ee28 (GHSA-vc97-vgww-qggv) the key file's KDF rounds have no limit;
- without an advisory, reachability to be judged: bf7fa4c1 use after free of ignored extended data; 358d51bc and 823a2286 double free of the packet's payload; 262c97f7, 0fcb6625, 209522cb reads past the end in key parsing; 102e4448 the same in `known_hosts` lines; 10c374ca and 48eb7c9f the Windows backend; 7b1fdaa1 the state after a failed password login;
- with an advisory, reachability to be judged: 7be4b001 the channel window, 22bba2ef the key exchange methods, 3bf32257 the banner, 44cd1c28 known hosts (the plug-in does not call `libssh2_knownhost_*`);
- 42e33d81 (GHSA-6c79-444r-wx26) and 70864b47 (GHSA-949f-w9qj-9q6h) overflow with encrypt-then-MAC: not reachable today, the plug-in offers no `-etm` MAC.

Merged from `sftp-link-length-of-the-reply-is-not-checked` (SFTP: a hostile server makes the program read past a reply when it resolves a link):

By reading at 77d2e9d33 (not reproduced with a server):
- `src/common/dep/libssh2/src/sftp.c` `sftp_symlink`: `link_len = _libssh2_ntohu32(data + 9)` is compared only with the caller's `target_len`, then `memcpy(target, data + 13, link_len)`; `data_len` is checked only to be at least 13.
- `src/plugins/sftp/session.cpp` `CSFTPSession::ReadLink` calls it with the size of its buffer (kept small in 528, which bounds the read, not the defect).
- Found by the work on SFTP paths in 528 (`specs/528-plugin-long-paths/fix-log.md`).

## Expected

Every upstream security fix after 1.11.1 that concerns code compiled into the SFTP plug-in is either in the vendored copy as a recorded local patch (`readme.txt`, with the upstream commit) or listed there as not reachable with the reason; the large-length and short-packet cases and the ones a test server can produce have a regression next to `run_hostile_open.cmd`. When a newer libssh2 release exists by then, that release is vendored instead and the patches it contains are dropped.

Merged from `sftp-link-length-of-the-reply-is-not-checked` (SFTP: a hostile server makes the program read past a reply when it resolves a link):

A reply whose length does not fit the received packet is refused as a protocol error and nothing behind the packet is read; a correct reply works as before. The local change is listed in `src/common/dep/libssh2/readme.txt`, and a check of the SFTP harness with a hostile reply fails without it.

## Decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants the item finished whole (2026-12-23)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, each different and recorded in `fix-log.md`, and ten review rounds with MUST findings (a stop for no progress only when three reviews in a row repeat the same MUST finding unchanged) - more rounds of testing are allowed so that the item closes successfully (2026-12-23)

## Approach

Proposed (discussed with the maintainer 2026-12-23, not a decision): no newer libssh2 release exists (1.11.1 is the latest, master is 1,174 commits ahead), so do not vendor master. Take over the upstream commits one by one as recorded local patches in `src/common/dep/libssh2/readme.txt`: first those a hostile server reaches with what the plug-in offers (97acf3df, 15257c08, 9438f90a, b5c37a91, ce2a7b80, e3379a5c, 7f28c290, b9254798, 0a17ea04, 83072b0e, 5d27ee28, and the unchecked link-length reply merged in below); then judge each remaining one and record it as taken over or not reachable with the reason. Extend `src/plugins/sftp/test/hostile_open_server.py` / `run_hostile_open.cmd` to send the huge and the short packet length, a zero packet size and a link reply with a false length - each must fail before the fix (negative control) and be refused after it; `sftp_smoke` and the key login harness stay green after every patch. As a further layer, consider moving `chacha20-poly1305@openssh.com` from the first place in `ApplyAlgorithmPreferences` (also helps against Terrapin) - it is no substitute for the patches.

Merged from `sftp-link-length-of-the-reply-is-not-checked` (SFTP: a hostile server makes the program read past a reply when it resolves a link):

`if(link_len > data_len - 13)` before the copy (both unsigned), freeing `data`. Check whether a newer libssh2 has the same fix (item update-vendored-zlib-sqlite-libssh2) and the other length fields of `sftp.c` the same way.

## Notes

2026-12-23: the maintainer merged related items into this one to save runs; every *Expected* above, its own and the merged ones, is part of this item.

## Log

- 2026-12-22 — created (source measure:532)
- 2026-12-22 — severity 7 -> 8, 97acf3df added (review:532)
- 2026-12-23 — proposed approach recorded
- 2026-12-23 — Problem of sftp-link-length-of-the-reply-is-not-checked merged in
- 2026-12-23 — Evidence of sftp-link-length-of-the-reply-is-not-checked merged in
- 2026-12-23 — Expected of sftp-link-length-of-the-reply-is-not-checked merged in
- 2026-12-23 — Approach of sftp-link-length-of-the-reply-is-not-checked merged in
- 2026-12-23 — merged with sftp-link-length-of-the-reply-is-not-checked to save runs (maintainer 2026-12-23)
- 2026-12-23 — merge note
- 2026-12-23 — moved to Next position 1
- 2026-12-23 — maintainer decisions of the batch of 2026-12-23
- 2026-12-23 — verified at 4d013390c: reproduced at 4d013390c with a raw hostile SSH server and a page-guarded client: 41 of 132 rows fail, among them crashes on huge and short packet lengths and on a false link length
- 2026-12-23 — run started, feature 538
