libssh2 - client-side SSH2 / SFTP library
https://libssh2.org / https://github.com/libssh2/libssh2

Vendored version: release 1.11.1 (16 October 2024), tag libssh2-1.11.1
  commit a312b43325e3383c865a87bb1d26cb52e3292641
  include\ comes from the release archive libssh2-1.11.1.tar.gz (SHA-256
  d9ec76cbe34db98eec3539fe2c899d26b0c837cb3eb466a56b0f109cabf658f7): only
  the archive carries the final version, the tag says "1.11.1_DEV"
  (feature 532; until then the tag's headers were here). The rest of the
  code is the same in both. 1.11.1 was the newest release on 2026-12-22.
License: BSD-3-Clause (see COPYING; notice recorded in doc\third_party.txt)

Layout (trimmed upstream tree - no docs/examples/tests/build files):
  include\   public headers (libssh2.h, libssh2_sftp.h, libssh2_publickey.h)
  src\       implementation (.c/.h)

How it is built (no standalone project):
  The sftp plugin (src\plugins\sftp\vcxproj\sftp.vcxproj) compiles the
  sources directly with the preprocessor define LIBSSH2_OPENSSL (since
  feature 572; until then LIBSSH2_WINCNG) and links the static library
  src\common\dep\openssl. crypto.c
  #includes the selected backend, therefore the backend files
  (wincng.c, openssl.c, mbedtls.c, libgcrypt.c, os400qc3.c) are vendored
  but MUST NOT be compiled as separate translation units.
  zlib compression (LIBSSH2_HAVE_ZLIB) is not enabled.

IMPORTANT build note (Debug builds):
  The libssh2 C files MUST be compiled with /RTCc (SmallerTypeCheck) and
  /RTC1 (BasicRuntimeChecks) DISABLED - sftp.vcxproj sets
  <SmallerTypeCheck>false</SmallerTypeCheck> and
  <BasicRuntimeChecks>Default</BasicRuntimeChecks> on every libssh2 ClCompile
  entry. libssh2's crypto/transport code legitimately truncates integers to
  smaller types; the shared plugin Debug property sheet enables /RTCc, whose
  run-time check calls abort() on such truncation and crashes the Debug build
  during the SSH handshake. This was found via the runtime smoke test
  (test\sftp_smoke.c) - the Release build was unaffected because it does not
  use /RTCc.

Local patches (re-apply when updating; marked "Tandem Commander local patch"):
  The patches of src\wincng.c below are NOT COMPILED any more (feature 572).
  They stay, as the file does, so that a build with LIBSSH2_WINCNG keeps
  working; nothing tests it. The patches of the other files are in use.
  - feature 051, src\pem.c: readline_memory() fails at end of buffer and
    both scan loops of _libssh2_pem_parse_memory() carry bounds guards.
    Upstream 1.11.1's readline_memory can never fail, so feeding any key
    without the expected classic-PEM marker (e.g. an OpenSSH-container
    key routed there by the WinCNG backend) spun the header-scan loop
    forever - a CPU-bound hang. Upstream later rewrote the reader
    (pem_readline fails at EOF); this patch is the minimal equivalent.
  - feature 051, src\pem.c: _libssh2_pem_parse_memory() gained a
    passphrase parameter and the Proc-Type/DEK-Info decryption branch
    ported from _libssh2_pem_parse(), so classic PEM keys encrypted with
    a passphrase load from memory (the plugin's only path). Differences
    from the FILE variant: an encrypted key without a passphrase and a
    PKCS#7 padding mismatch after decryption (i.e. a wrong passphrase)
    both return LIBSSH2_ERROR_KEYFILE_AUTH_FAILED via _libssh2_error();
    on failure *data is freed (the FILE variant frees the wrong pointer).
  - feature 051, src\libssh2_priv.h: prototype of
    _libssh2_pem_parse_memory() updated for the passphrase parameter.
  - feature 051, src\os400qc3.c: the six _libssh2_pem_parse_memory()
    call sites pass NULL for the new passphrase parameter (PKCS#8
    decryption happens inside rsapkcs8privkey/rsapkcs8pubkey there).
    Not compiled; kept consistent so a future backend switch compiles.
  - feature 051, src\wincng.c: OpenSSH-container (openssh-key-v1) key
    support and real error codes on the WinCNG in-memory key paths, so
    libssh2_userauth_publickey_frommemory(pubkey=NULL) works with the
    keys ssh-keygen writes by default since OpenSSH 7.8:
      * _libssh2_wincng_load_private_memory() forwards the passphrase
        (it was discarded) and propagates the decrypt verdict.
      * _libssh2_wincng_rsa_new_private_openssh() /
        _libssh2_wincng_rsa_new_openssh_frommemory(): parse the container
        private-key section (n, e, d, iqmp, p, q) and import the key as
        BCRYPT_RSAPRIVATE_BLOB (e, n, p, q); CNG derives the rest.
        Hooked into _libssh2_wincng_rsa_new_private_frommemory() as the
        fallback when classic PEM parsing fails.
      * _libssh2_wincng_ecdsa_new_private_frommemory(): accepts the raw
        PEM text of an OpenSSH container (callers always pass PEM text,
        but the function expected the base64-decoded container, so it
        could never succeed from memory) and reuses
        _libssh2_wincng_parse_ecdsa_privatekey().
      * _libssh2_wincng_pub_priv_openssh_keyfilememory(): derives method
        name + SSH wire-format public key blob from a container key
        (RSA: e, n; ECDSA: type, curve, Q) for public-key derivation;
        unsupported key types (e.g. ed25519 - WinCNG cannot do it) fail
        immediately with LIBSSH2_ERROR_METHOD_NOT_SUPPORTED.
      * failure paths in the *_frommemory functions set real libssh2
        error codes (LIBSSH2_ERROR_FILE / METHOD_NOT_SUPPORTED /
        KEYFILE_AUTH_FAILED) instead of returning bare -1; the sftp
        plugin classifies failures by these codes.
    Verified by src\plugins\sftp\test\run_keyauth.cmd (7 scenarios).
  - feature 051, src\wincng.c: _libssh2_wincng_ecdh_gen_k() frees the
    bignum the caller passed in before allocating its own, and NULLs
    *secret after freeing it on the failure path. kex.c's ecdh_sha2_nistp
    allocates exchange_state->k via _libssh2_bn_init() and passes its
    address; the function simply overwrote the pointer, leaking one
    16-byte bignum per ECDH key exchange - i.e. per SSH session, which the
    Debug build reports as "Detected memory leaks!" on exit - and left a
    dangling pointer that the caller's cleanup freed a second time. An
    upstream defect in the WinCNG ECDH support, independent of the
    key-format work above; found by the harness's CRT leak check.
  - feature 217, src\wincng.c: _libssh2_wincng_bignum_trim() drops the
    leading zero bytes of a big-endian bignum; the raw (EC)DH secret, the
    DH public value e and the fallback secret are trimmed, so K and e are
    hashed as minimal mpints (about one key exchange in 256 failed with
    "Unable to exchange encryption keys"; upstream fixed the same later).
    _libssh2_wincng_ecdh_gen_k() destroys the server's public key handle
    and the agreed secret on every path (two CNG objects leaked per
    connection).
  - feature 217, src\session.c: replaced in feature 538 by upstream's
    815aaf82, which releases the server's host key object and all key
    exchange data in session_free() whatever the state is.
  - feature 531, src\userauth.c: userauth_list() releases the list and the
    banner of an earlier call before it stores new ones. The SFTP plugin asks
    for the methods again after each step of a login in several steps; every
    repeated call leaked the previous list.
  - feature 476, src\sftp.c: sftp_open() sets data = NULL after freeing the
    STATUS (FX_OK) reply, before it waits for the HANDLE. The wait leaves
    data untouched when it fails with anything but EAGAIN or
    BUFFER_TOO_SMALL, and the error branch freed the reply a second time -
    a double free chosen by the server. CVE-2026-66032
    (GHSA-83r8-6c29-8gwr); upstream commit
    5e4776146552d898b9c0e1b313cd093fa8dc92d0 "Prevent dangling pointer by
    nullifying data (#2180)", the same line. Drop this patch when a release
    that contains that commit is vendored. Verified by
    src\plugins\sftp\test\run_hostile_open.cmd (a hostile paramiko server;
    the unpatched tree fails its two okbad rows with a double free).

  - feature 538, include\libssh2.h and 17 files of src\: the fixes upstream made
    after 1.11.1 (up to master 42e3e67e of 2026-12-22) in code the SFTP plugin
    runs, ported one by one; no release contains them yet. The names are those
    of 1.11.1 (upstream renamed its internal functions later); a macro of
    theirs (SSH2_SAFEFREE, SSH2_IS_LITERAL) and the error code
    LIBSSH2_ERROR_STORE_OVERFLOW came along. DROP all of them when a release
    that contains them is vendored; the verdict on every one of the 531 commits
    is in specs\538-sftp-libssh2-fixes\research.md. Taken, oldest first:
      2fb5803c Fix possible double free if key in error cases (#1550)
      8cad398b _libssh2_base64_decode() handle malformed data (#1551)
      1ac1ff44 kex.c: fix possible null pointer dereference in
               diffie_hellman_sha_algo() (#1508)
      d8ae40ba Fixes when server/client uses encryption method with integrated
               MAC and the other doesn't (#1582)
      51b35d1b fix two NULL checks
      31ec5a8b packet: authagent_open: fix failure packet length (#1701)
      2dae3024 Update sftp_symlink to avoid out of bounds read on malformed
               packet #1705 (#1717)
      4ed26f57 Fix sftp_symlink when getting SSH_FXP_STATUS response (#1731)
      ae0a2316 kex: missing free() when random data cannot be generated (#1780)
      a93359ad packet: move size check to before size manipulation (#1704)
      ce2a7b80 session.c: fix heap-buffer-overflow in session_startup() (#1799)
      00b17231 Add validation for data length and padding in pem files (#1797)
      358d51bc transport.c: Avoid possible dubble-free (#1800)
      2b71623a Fix incorrect frees on errors #1802 (#1803)
      80981c76 channel: in channel_free, find all members in session structure
               with the channelpointer and free and clear those entries (#1753)
      18c3a345 transport.c: Handle invalid etm packet padding (#1814)
      83072b0e packet.c: Fix possible heap overflow in SSH_MSG_CHANNEL_REQUEST
               #1815 (#1816)
      7dd4493b sftp: missing FREE in error condition (#1806)
      39f14b87 transport.c: use constant time function for MAC memcmp() (#1824)
      fe907ca4 kex.c, packet.c: Validate DH prime range, validate server
               extensions count (#1825)
      a0057aef Add window size bounds checking (#1848)
      590cdfe7 Improve bounds checking in exit-signal sig name handling (#1859)
      47a49a5c packet.c: check exit_signal allocation before memcpy (#1861)
      f8b9fc5b wincng.c: Additional input validation (#1860)
      17626857 packet: check _libssh2_get_string() return in EXT_INFO handler
      ba2a7ff9 userauth: various fixes to _libssh2_key_sign_algorithm()
      b671ac9b userauth: various fixes to _libssh2_key_sign_algorithm() (cont.)
      456b9b94 packet: fix packet bounds check in packet_authagent_open()
      06e5f49f packet: fix bounds checks
      412e9df8 src: verify _libssh2_store_bignum2_bytes() success
      5efc68df pem.c: Add additional bounds checks to read_asn1_length #2011
               (#2028)
      56c12e9d pem, wincng: fix checking for OpenSSH PEM magic string
      d328895f hostkey: reject zero-length inner signatures
      25c99065 wincng: validate arguments in wcng_reverse_bytes()
      2f7f107f wincng: fix leaking *secret on error in ssh2_ecdh_gen_k()
      cf4ba378 wincng: fix leaking hAlgAES_ECB handle on deinit
      4d60ec37 kex.c: check for lang_cs and lang_sc values #2016 (#2044)
      97acf3df transport.c: Additional boundary checks for packet length (#2052)
      8eb4953c wincng: fix potential NULL deref in
               wcng_uncompressed_point_from_publickey()
      e3379a5c sftp.c: cap readdir response size and fix window adjust overflow
               (#2133)
      9ffbe62b channel.c: Check open_data length before accessing reason_code
               (#2140)
      823a2286 transport, session: fix payload memory leak and potential
               double-free
      926203ef kex: verify ssh2_dh_secret() success
      74ecd109 crypto: ssh2_dh_key_pair() reject group_order <= 0, where missing
      8b5acaa9 wincng: fix to bail out on ECDH key export fail
      45041199 wincng: fix NULL deref on OOM in ssh2_ecdsa_verify()
      15621fa9 channel: fix refund bytes for DATA packets in
               ssh2_channel_flush()
      5131a70a transport: fix potential deadlock in ssh2_transport_send()
      a196a090 wincng: fix memleak on fail path in ssh2_ecdsa_verify()
      fe34a066 wincng: fix NULL deref on OOM in ssh2_ecdsa_sign()
      41140636 wincng: fix leaking objects on ECDSA context OOM
      42e33d81 transport: fix potential heap overflow on ETM decrypt
               [GHSA-6c79-444r-wx26]
      092b2829 sftp: reject bad readdir name counts and clear stuck dir state
      d69ee04e transport: fix two memleaks on error paths in
               transport_fullpacket()
      815aaf82 session: free kex buffers unconditionally in
               libssh2_session_free()
      00986be1 wincng: fix NULL derefs on OOM in wcng_pub_privkey_file_parse()
      16879e47 wincng: cap private key components in
               wcng_pub_privkey_file_parse()
      3b84c15c pem: fix ssh2_pem_parse_blob() memleak in no-MD5 builds
      2877fa64 transport: fix to translate low-level crypt result to LIBSSH2
               error code
      12a8bda8 crypt: fix propagating get_len() error code in
               ssh2_transport_read()
      15257c08 crypt: fix length underflow on short chacha20-poly1305 packets
               [GHSA-x4g5-mgfc-cxvv]
      0fcb6625 pem: null-terminate decrypted OpenSSH key buffer to fix OOB read
      262c97f7 src: fix potential OOB reads in EDCDA/ED25519 OpenSSH-formatted
               key parsing
      f4ae1d5a misc: make ssh2_copy_string() add a null-terminator
      bf7fa4c1 packet: fix use-after-free of ignored extended data on eagain
      0d275121 sftp: fix memleak on OOM in sftp_init()
      0a17ea04 packet: fix memleak on receiving multiple exit-signal packets
               [GHSA-53q9-wmqr-fh7c]
      75b472cf session: free keyboard-interactive state in session_free()
      cdbda3cd sftp: free response buffer on sftp_read() protocol-error paths
      48eb7c9f wincng: fix allow/free mismatch with wcng_load_priv() return
               buffers
      9438f90a sftp: fix handling unexpected EOF in sftp_packet_read()
               [GHSA-2q3j-q544-xxp7]
      b5c37a91 channel, packet: validate packet size received from server
               [GHSA-4q73-hh48-fmr8]
      01d0c895 wincng: fix ECC private key blob allocation size
      10c374ca wincng: check bignum length and resize result in
               wcng_bn_mod_exp()
      7f28c290 wincng: validate Diffie-Hellman public value in ssh2_dh_secret()
               [GHSA-m9rg-h9jv-9gvh]
      5d27ee28 pem: cap accepted KDF rounds in pem_parse_data_openssh()
               [GHSA-vc97-vgww-qggv]
      87a0fb35 userauth: free list packet on oversize methods in
               userauth_list() error path
      3209951d userauth: free key method when userauth_key_sign_algs() fails
      b9254798 sftp: fix double free after failed write in sftp_mkdir() (#2706)
      70864b47 Check for valid packet_length when using etm #2676
               [GHSA-949f-w9qj-9q6h]
      020f6332 Use ssh2_explicit_zero for secure memory zeroing (#2715)
               [GHSA-8hw3-rc4g-4gch]
      22bba2ef kex: do not match sudo KEX methods from server (#2707)
      ba116d0e pem: free cipher context on invalid padding in ssh2_pem_parse()
               (#2690)
      6125bfe5 sftp: reject NAME reply to SYMLINK request in sftp_symlink()
               (#2675)
      441ca6df transport: reject packets with an empty payload (#2685)
      7be4b001 Eliminate redundant byte adjustments in channel.c (#2727)
      dd154670 sftp: clear attributes on STATUS OK reply in sftp_fstat() (#2729)
      5a3462b1 kex: defer cipher/MAC/comp swap to kex_finish on rekey (#2681)
      41d8bb69 pem: reject indefinite-length DER in pem_read_asn1_length()
               (#2702)
      c21c2cba sftp: resume short writes instead of resending the request
               (#2736)
    Our own additions of the same feature (not upstream; check whether a new
    release has them before dropping):
      * transport.c: the buffer of a packet is released and forgotten on every
        path that refuses it; the length of an encrypt-then-MAC packet is read
        before it is checked. fullpacket() hands the payload over before it
        calls _libssh2_packet_add(): upstream's 823a2286 (still so in 42e3e67e)
        clears p->payload after the call and so loses the packet the key
        exchange inside it has begun to read - a crash when the server sends a
        KEXINIT and a part of the next packet together (upstream has an open
        request for it with another change, #2754). Another open request there,
        #2741, is about decrypt() and a length that is not whole blocks.
        _libssh2_transport_send() runs the key exchange first when the packet
        being sent is the key exchange's own: upstream's 5131a70a (still so in
        42e3e67e) only tries the caller's packet again and an upload during
        which the server starts a key exchange stands still until the
        time-out. The same for an answer the packet reader was sending (not
        in upstream either). A packet whose send failed is not pending any
        more. _libssh2_transport_send() also takes the block size after the
        key exchange, which may change the cipher. decrypt() refuses a length
        that is not whole blocks instead of asserting it.
      * channel.c: _libssh2_channel_write() refuses a shorter buffer than the
        write it left unfinished, unless that write is already in the output
        buffer; with the window exhausted it waits for a writable socket too
        while a packet of ours (a KEXINIT) is not sent.
      * keepalive.c, session.c, libssh2_priv.h: the keepalive message is kept in
        the session, not on the stack, and _libssh2_transport_send() finishes a
        partly sent one before the caller's packet;
        _libssh2_wait_socket() finishes it as well and lets the caller try again
        when a message that went out cleared its direction. 1.11.1
        and upstream stop an upload there until the time-out.
      * kex.c: the host key of the previous key exchange is released on a
        rekey (105 bytes leaked by each one).
      * sftp.c: a file handle whose length does not fit the reply is refused
        (upstream shortens it); a packet of fewer than 5 bytes is refused at
        once instead of waiting for the rest of its header; the state of an
        operation is reset after a too short reply; the unsent posix-rename
        request is released at shutdown.
      * wincng.c: _libssh2_wincng_bignum_resize() refuses the length 0
        (realloc would free the block and leave it in the bignum).
    Not taken because the plugin does not reach the code - look again when
    the plugin starts to use it:
      * agent, public key subsystem, known hosts, scp, security keys, X11 and
        port forwarding (among them the advisories fixed by 44cd1c28,
        a13bb6c7, b4e6761d, 4884fc61 and 102e4448);
      * zlib (7bcb223b, e8f815d3, d4e57803, d48eaede), the other crypto
        backends (among them GHSA-c4f7-cvfc-33j7, a2ed82d4), Ed25519, X25519
        and ML-KEM;
      * a custom banner (3bf32257), a password-change callback (7b1fdaa1,
        af1b5019), a public key blob from the caller (209522cb), open_ex_r
        (21840ddf), the none MAC (91b0d464);
      * wraps of a 32-bit size_t (ff50682c, c097c681, 66d73ffe, 2fedc0b3,
        338f4e50): the plugin is x64 only;
      * 256d04b6: the sum of the name and password lengths is an unsigned int,
        it wraps on x64 too, but the plugin passes both from small fixed buffers.
    Not wanted: 343e55fe (the plugin tells LIBSSH2_ERROR_BUFFER_TOO_SMALL
    apart: the listing ends with the message that a name is too long and the
    session stays; never read on after it, the rest of the batch is gone); 826fdb28, 6019f6f0, 49d44ac8 (the plugin's
    allocator wipes everything it frees, feature 531). GHSA-p6p8-66vc-3f24
    (59329f34) corrects only the documentation of the keyboard-interactive
    answers; the plugin's answers come from the heap its allocator frees.
    Verified by src\plugins\sftp\test\run_hostile_packets.cmd (a hostile SSH
    server; the tree before this feature fails 76 of the 199 rows it had then).

  - feature 541, src\session.c, session.h, transport.c, channel.c, packet.c,
    sftp.c, libssh2_priv.h: the operation time-out and the keepalive interval
    are two times, 1.11.1 and upstream mix them. Not upstream; a release that
    corrects _libssh2_wait_socket() replaces the first point only.
      * _libssh2_wait_socket(): a keepalive message that is due is sent and the
        wait goes on (it ended with LIBSSH2_ERROR_TIMEOUT). The time-out is
        checked on every pass, counted from the last channel data that moved
        (data_moved, data_partial, set in transport.c); where 1.11.1 checks it,
        still from the start of the call. A direction cleared by a key exchange
        that ended inside the keepalive's send lets the caller try again.
      * the time-out is measured by _libssh2_now_ms(), not in whole seconds.
      * a blocked send waits for a writable socket only (send_blocked() in
        transport.c, the exhausted window in channel.c): with unread data the
        wait was a busy loop.
      * the library's own limit of 60 s for an answer (packet_read_timeout)
        does not end a wait that has an operation time-out.
    Verified by the rows ka-* and no-ka-* of run_hostile_packets.cmd and by
    specs\541-sftp-keepalive-timeout\probe\random541.py.

  - feature 564, src\kex.c, misc.c, session.c, packet.c, transport.c,
    channel.c, libssh2_priv.h: the plugin offers the encrypt-then-MAC (ETM) algorithms
    (GitHub issue #46), whose code nothing ran before. Not upstream.
      * kex_agree_methods() records which kind of algorithm has nothing in
        common, in fixed texts only; a failed key exchange keeps its reason
        (LIBSSH2_ERR_FLAG_FINAL, also in _libssh2_wait_socket()) and ends the
        session.
      * session_disconnect() sends nothing on a dead connection: with half of
        the new keys the message crashed.
      * _libssh2_packet_add() returns every error of a renewal of the keys, not
        only EAGAIN: the caller waited for its time-out.
      * fullpacket() refuses a packet whose MAC could not be computed; it was
        compared with zeros.
      * _libssh2_channel_free() calls close_cb on a dead connection too: the
        SFTP structure was never freed.
    Verified by the rows of ETM_ROWS in run_hostile_packets.cmd (the tree of
    1.11.1 without the fixes of feature 538 crashes in 38 rows) and by
    specs\564-sftp-etm-macs\probe\openssh564.py. A new version of libssh2 has
    to pass them before it is shipped.

  - feature 572, the build with OpenSSL 3.5. Not upstream.
      * src\openssl.c is REWRITTEN for OpenSSL 3 only (about 1,700 lines for
        5,200): the functions of openssl.h with their contracts, new insides.
        The file of 1.11.1 has the faults of a dozen later commits of upstream
        in several copies each, and upstream's present file belongs to a tree
        with other names and parameters. Why, and what is stricter than
        upstream: specs\572-sftp-openssl\research.md, decision 3 and section 6.
        Left out on purpose: ML-KEM (not in 1.11.1), keys from files, security keys (sk-*), DSA, RSA
        signatures with SHA-1, other libraries and older versions; these
        functions answer with an error.
      * src\mac.c: mac_method_none_init() says that the key was not kept, else
        it is lost with every AES-GCM exchange.
      * src\transport.c: with AES-GCM a length that is not whole blocks is
        refused before memory is taken by it (RFC 5647, 7.2).
      * src\pem.c: an OpenSSH key file encrypted with chacha20-poly1305 is
        refused. Its decryption takes a whole packet and read behind the end
        of the file. At most 2^14 rounds of bcrypt (upstream: 2^20).
      * src\userauth.c, src\libssh2_priv.h, include\libssh2.h: an RSA key never
        signs with SHA-1. A server that announces nothing is asked for
        rsa-sha2-512, and if it refuses the key for rsa-sha2-256; upstream
        tries ssh-rsa. No common algorithm is LIBSSH2_ERROR_ALGO_UNSUPPORTED.
        libssh2_userauth_publickey_sha2_refused() (new) says that both were
        refused, or that the server's list has no RSA signature at all: then
        it is not certain that SHA-1 is the trouble, for the text of the
        plugin.
        LIBSSH2_NO_RSA_SHA1 must not be defined: it also takes the type
        "ssh-rsa" away from the host keys.
    Verified by the rows of NEW_ROWS in run_hostile_packets.cmd and by
    specs\572-sftp-openssl\probe\matrix572.py.

How a fix of upstream's openssl.c is carried over, as long as ours is kept:
  the text of a commit will not apply. Find the function it changes (upstream
  says ssh2_x where we say _libssh2_x), read ours of that name, decide
  whether it has the fault, correct it by hand and add a row to the suite that
  fails without the correction. A commit that only touches what is left out
  (see above) needs nothing. Write the verdict here. Read up to master
  2f9e833 of 2026-12-31: nothing open.

How to update:
  0. Decide about src\openssl.c first: take the new release's own file (then
     the rows of NEW_ROWS and matrix572.py have to pass with it, and each point
     of "stricter than upstream" and of section 6 is checked in it), or keep
     ours and compare it with the new one function by function, openssl.h too.
  1. Download the release archive libssh2-<ver>.tar.gz from https://libssh2.org
     (not a git tag: its version text ends in _DEV and matches no release).
  2. Replace include\*.h and src\*.c/src\*.h with the new tree
     (copy only *.c/*.h; keep COPYING in sync).
  3. Update the version/commit above, doc\third_party.txt,
     architecture\04-dependencies.md and the SSH version text in PRIVACY.md
     (tools\check_vendored_versions.py, run by build.cmd, compares them),
     and check for new/removed .c files
     against the ClCompile list in sftp.vcxproj.
  4. python tools\build_vendored_notices.py. Run
     src\plugins\sftp\test\run_hostile_packets.cmd (without arguments and
     with each ETM MAC as the third one, see its head), run_hostile_open.cmd
     and run_keyauth.cmd.
  5. Rebuild and run the sftp plugin verification (specs\008-sftp-plugin\quickstart.md).
