# Fix log: 538-sftp-libssh2-fixes

Backlog item `sftp-libssh2-security-fixes-made-after-1-11-1`. Measured from commit 4d013390c.

## Before

- The vendored libssh2 was 1.11.1 with the patches of features 051, 217, 476 and 531. No newer release exists.
- `run_hostile_open.cmd` 8 of 8, `run_keyauth.cmd` 7 of 7.
- New `run_hostile_packets.cmd` (a hostile SSH server written for the test; every allocation of the client ends at an
  inaccessible page) against the unpatched tree: **111 of 153 rows pass, 42 fail**:
  - crash (access violation): chacha20 packet length fffffff0, 1, 2 and 3; the client's strict-kex name in the server's
    KEXINIT; ECDSA signature numbers that are too long; a repeated `server-sig-algs`; a link and a real-path reply with a
    length of 900 or one more than sent; a key exchange that changes chacha20 to CTR; three damaged PEM key files (these
    three only with an allocator that is not the C heap, see below);
  - endless: the count of EXT_INFO, the end of the channel inside an SFTP message, a key exchange from CTR to chacha20;
  - blocks never released or of a size chosen by the server: chacha20 length ffffffff, a wrong tag, exit-signal twice or
    with a false length, READ with more than asked or a false length, a 4 GB listing;
  - double free: a request whose sending fails (`mkdir-drop-during-write`);
  - accepted: a 1024-bit group, a file handle longer than its reply, a short SERVICE_ACCEPT;
  - only the time-out ended them: empty payloads, a packet size of 0, too short SFTP packets, the end of the channel;
  - a correct server with different ciphers in the two directions could not be used at all.

## After

- 90 of the 531 later commits that touch a compiled file are ported (list in the vendored `readme.txt`, the verdict on
  each one in `research.md`).
- `run_hostile_packets.cmd`: **153 of 153**, since review 1 **165 of 165**, since review 2 **180 of 180**, since review 3 **187 of 187**, since review 4 **197 of 197**, since review 5 **198 of 198**, since review 6 **199 of 199** (unpatched 1.11.1: 123). `run_hostile_open.cmd` 8 of 8, `run_keyauth.cmd` 7 of 7.

## Method and traps

- Upstream renamed its internal functions, so a script translated the names back and `patch` applied the commits in
  their order. `patch` put several hunks into the wrong function without a word (it accepts a fuzzy place); the whole
  difference was therefore read, and those and the refused hunks were done by hand.
- Two runs of the test started in the same second drew the same `%RANDOM%`, shared one folder and tested the same
  program - the unpatched tree "passed". The runner now takes only a folder it could make itself.
- The rows with a server DH value of 0, 1 and p pass on both trees: Windows refuses those values itself.

## Findings fixed on the way (severity 5 or less)

- Rekey: the ECDH exchange lost the previous copy of the host key, 105 bytes each time (rows `rekey-*`). Upstream still
  has it.
- An SFTP packet of fewer than 5 bytes waited for the rest of a header that never comes, until the time-out (rows
  `version-short`, `sftp-length-4`). It is refused at once.
- A PEM key file read with the session's allocator was released with the C one. In the plug-in both are the same heap,
  so nothing broke; upstream's 48eb7c9f is taken anyway (rows `key-der-*`).
- `_libssh2_wincng_bignum_resize()` with length 0 would have left a released block in the number; refused.

## Review

Outside helpers: `agy` was at its usage limit and `codex` stopped without an answer (its provider's content filter);
neither gave a finding.

### Round 1 (one MUST, one SHOULD, three NOTE)

- **MUST, severity 8 - a crash the port itself brought in.** Upstream's 823a2286 clears `p->payload` after
  `_libssh2_packet_add()`; a KEXINIT makes that call run the key exchange, which reads the next packet into the same
  structure. When a KEXINIT and a part of the next packet arrive together, the clearing lost the half-read packet: its
  rest still arrived in the right (now leaked) buffer, but the finished packet was read through the NULL `p->payload` - by
  the move of a chacha20 payload or by the MAC check of aes-ctr. A key exchange after the login only. Unpatched 1.11.1 does not crash there; upstream's master still does. Fixed in
  `fullpacket()`: the payload is handed over before the call and taken back only when the call wants it again and no inner
  read has left its own packet. Rows `rekey-half-packet-chacha`, `rekey-half-packet-ctr`: they crash on the tree before
  this fix. The lesson: a taken upstream commit is not proof of itself - the rows sent whole packets only.
- **SHOULD, severity 4**: a too short SFTP packet returned -31, which `SftpRcIsDeadTransport()` reads as a healthy
  session; now -6 like the check below it. Rows `sftp-length-4`, `sftp-length-0-short` compare the code.
- NOTE: the reasons given for not taking 343e55fe and 4c8ff933 corrected.
- Taken from the reviewer: nine rows in which the packets of a key exchange arrive in two parts.
- The tree before these fixes passes 161 of the 165 rows, the fixed one all.

### Round 2 (one MUST, two SHOULD, one NOTE)

- **MUST, severity 8 - an upload stood still until the time-out when the server started a key exchange during it.** Again
  a taken upstream commit (5131a70a, unchanged in upstream's master): it finishes the caller's half-sent packet before the
  key exchange, but when the half-sent packet is the key exchange's own KEXINIT, the caller tries its own packet for ever
  and nobody finishes the other one. 1.11.1 does not hang there. Every large upload to a server that renews its keys would
  have been hit. Now the key exchange runs first when the packet in transmission is not the caller's.
- **SHOULD, severity 5**: `_libssh2_transport_send()` read the block size before the key exchange that may change the
  cipher; an upload over a change from chacha20 to CTR then failed (1.11.1 too). Read after it now.
- **SHOULD, severity 4**: the regression had no transfer. New rows `upload*` and `download*`: 1 MB each way with the
  content compared, a server that reads slowly, small socket buffers, key exchanges in the middle. The tree of round 1
  fails all eight `upload-rekey-*` rows.
- NOTE, severity 2: `decrypt()` asserted the length the server sent (a Debug build ended); refused now, rows
  `ctr-length-13`, `ctr-length-40`.
- With today's 180 rows: unpatched 1.11.1 passes 118, the tree after round 1 170, the fixed tree 180 (three runs).
- Checked against a real OpenSSH as well (a temporary container, `RekeyLimit 1M`, 20 MB each way, content by MD5): the
  tree after round 1 stops an upload at 5 MB with the time-out; the fixed tree and 1.11.1 pass both ways, 1.11.1 leaking
  104 bytes for every key exchange, the fixed tree nothing.

### Round 3 (no MUST, one SHOULD, three NOTE)

- **SHOULD, severity 5, in 1.11.1 too**: the deadlock of round 2 with another owner of the half-sent packet - an answer of
  `_libssh2_packet_add()` (window adjust after text on stderr, refusal of a global or a channel request) during an upload with
  a full send buffer. `_libssh2_transport_send()` lets the interrupted read finish it; the refusal of a channel request is kept
  in the session, because a continued send must come with the same address. Rows `upload-stderr`, `upload-global-request`,
  `upload-channel-request` and three with key exchanges: all six fail on the tree before this fix.
- NOTE, severity 3, in 1.11.1 too: closing a file while one of its WRITE requests is only partly sent loses the session -
  Inbox item `sftp-closing-a-file-in-the-middle-of-a-send-loses-session`.
- NOTE: the row counts in the readme corrected.
- The reviewer's randomized correct server (window, packet size, ciphers, buffers, key exchanges, requests, pauses) on the
  final tree: **317 of 317** runs of operations that end what they start; 1.11.1 passes 39 of the 80 runs of its mode `all`
  (crashes, time-outs, leaks) and 74 of 79 of `global`. One run in the reviewer's own copy had ended with a code and no
  message; it did not come back in these runs.
- 187 rows today: the final tree 187 (three runs), the tree before this round 181, unpatched 1.11.1 118.

### Round 4 (narrow, the commit of round 3; no MUST, two SHOULD, two NOTE)

- **SHOULD, severity 5, brought in by round 3**: a write its caller gave up before a byte of it was sent was sent later from
  the next caller's shorter buffer - bytes behind the buffer were read. The plug-in does not get there (it does not use a
  session after a failed write). The reviewer's reproduction crashed 27 of 90 runs, now 0 of 90: such a write is refused.
  The refusal first ignored that a write partly sent already lies in the output buffer; closing then hung (15 of 18
  `upload-*` rows). It refuses only a write that is not in transmission.
- **SHOULD, severity 4**: a packet whose send failed stayed pending, so releasing the session waited 12 to 18 s and leaked.
  Now it ends at once. Rows `upload-silent-*` and `upload-reset-global-request`.
- **Two more standstills, in 1.11.1 too**, found by repeating the randomized server's rare failures instead of calling them timing:
  - the window of the server is used up while our KEXINIT is only partly sent: the write waited for a readable socket only.
    Seed 3030 passed 3 to 5 of 16 runs, now 16 of 16. Rows `upload-small-window-rekey*`;
  - a keepalive message sent only partly was finished by nobody, and one that went out made the wait forget that the caller
    wants to write. The plug-in switches keepalive on (`session.cpp`). Seed 3060 passed 37 of 40 runs, now 120 of 120. Rows
    `*-keepalive*`; `upload-keepalive` depends on timing, on the tree before this fix it failed one run of two.
- NOTE, severity 3: the keepalive message lay on the stack while pending; fixed with the above.
- NOTE, severity 3, in 1.11.1 too: with keepalive on, a server silent longer than the keepalive interval ends the call with -9 -
  Inbox item `sftp-keepalive-interval-shortens-the-operation-time-out`.
- The randomized server on the final code: **354 of 354** in the four modes. 197 rows: all pass; unpatched 1.11.1 passes 122.

### Round 5 (narrow, the commit of round 4; one MUST, one SHOULD, three NOTE)

- **MUST, severity 7, brought in by round 4**: `_libssh2_wait_socket()` gave the caller its "wants to write" direction back after
  every keepalive. A caller that has sent everything and only waits for the answer kept a direction that nobody clears: the
  socket is always writable, so the wait never ended and took a whole processor, when the keepalive interval is not longer than
  the time-out and the server is silent. Now the wait finishes a pending keepalive itself and, when the direction was cleared,
  lets the caller try again - only the caller knows whether it has something left to send. On real sockets it came back in
  1 of 72 tries; the row `mkdir-keepalive-silent` refuses the message once in the client's own send function and so meets it
  every time: the tree of round 4 fails it, 1.11.1, the tree of round 3 and the fixed tree pass.
- **SHOULD, severity 4**: the same cause made an upload with a used-up window and a pending keepalive spin until the window came
  back (about a million waits, now under a hundred in the reviewer's copy with the same fix).
- NOTE, severity 3: of the rows added in round 4 only `upload-small-window-rekey*` and `upload-reset-global-request` fail every
  time on the tree before it; `*-keepalive*` and `upload-silent-*` depend on timing. They stay as rows of a correct transfer.
- NOTE, severity 3 and 2, both out of the plug-in's reach (it does not use a session after a failed write): a partly sent write
  given up by its caller reports its own length to a next caller with a shorter buffer; a send after a hard send error could
  put a packet into the middle of the lost one, which the server refuses.
- GUI probe 133 on the build of round 4: 71 PASS, 5 FAIL - the four known rows and `UPFAIL`, in which not even the Copy box of
  the program opened (the machine was under the reviewer's load). Repeated alone: 6 of 6 PASS.

### Round 6 (narrow, the commit of round 5; no MUST, two SHOULD, one NOTE)

- **SHOULD, severity 4, brought in by round 5**: when the wait's own send of a pending keepalive met a lost connection, no error
  was recorded; `libssh2_sftp_opendir()` returned NULL with the code 0, which the plug-in does not read as a dead session. The
  code is recorded now; row `opendir-keepalive-reset`, which fails on the tree of round 5.
- **SHOULD, severity 6, in 1.11.1 too**: with a keepalive interval not longer than the time-out, an upload whose packet is partly
  sent while unread data waits from the server ignores the time-out and spins. To the backlog (rule 11): part of the item
  `sftp-keepalive-interval-shortens-the-operation-time-out`, the same function mixes both times.
- NOTE, severity 4, in 1.11.1 too: a download can stand still behind its own half-sent window adjust; seen only with artificial
  refusals of the send function. Added to `sftp-closing-a-file-in-the-middle-of-a-send-loses-session`.
- The standstills of rounds 4 and 5 stay cured (120 of 120, and 5 of 5 against 0 of 5). No review after this one: its only
  correction in the library is the recorded error code.
- GUI probes on the build of round 5: 258 PASS 19, FAIL 1; 133 PASS 72, FAIL 4 - the same known rows as with the library of `main`.

## Real OpenSSH with a very frequent key renewal (asked for by the maintainer, 2026-12-23)

`probe/openssh538.py`: temporary containers of the image `tandem-sftp-test` (OpenSSH 9.6p1) with `RekeyLimit 1M 10s`, published
on 127.0.0.1 and removed at the end; the container `tandem-sftp` and its configuration are not touched. 50 MB up (SHA-256 on the
server) and down (compared by the client), by password, by an ECDSA key and by an RSA key, with every cipher the plug-in offers -
chacha20-poly1305, aes256 / 192 / 128-ctr; it offers no GCM - and with group14, group exchange, group16 and ECDH P-521.

| Tree | Legs passed | What fails |
|---|---|---|
| this feature (`probe/openssh_result.txt`) | **48 of 48**, 45 to 92 key renewals inside each transfer | - |
| unpatched 1.11.1 (`probe/openssh_result_before.txt`) | 18 of 48 | content always right; 104 bytes leaked by each renewal with ECDH |
| this feature after review 1 (same file) | 4 of 48 | 22 of the 24 uploads stop at the time-out (the MUST of review 2); the downloads after it find the short file |
