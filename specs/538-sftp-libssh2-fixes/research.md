# Research: libssh2 after 1.11.1

- **Decision**: single fixes as local patches. **Rationale**: no newer release; the development version renamed the
  internal functions and changed much more than faults. **Alternative**: vendoring the development version - rejected
  by the item.
- **Decision**: the fixes are applied in their upstream order on a copy of the tag, with the later internal names
  translated back, and the result is carried into the vendored copy. **Rationale**: the original hunks are kept as
  far as possible, which keeps the comparison with upstream easy.
- **Decision**: a hostile server of our own. **Rationale**: a library server sends only well-formed packets.

The verdict on every commit is in the table below (written with task T010).

## Every commit after 1.11.1 that touches a compiled file

The 531 commits (no merges) between tag `libssh2-1.11.1` (a312b433) and `42e3e67e` (master of 2026-12-22), newest first.
90 taken.

| Commit | Date | Subject | Verdict |
|---|---|---|---|
| bd78af40 | 2026-12-18 | Refactor comments for clarity in kex.c | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| b3c04ffb | 2026-12-18 | kex: zero-pad the ECDH secret in the mlkem-nistp hybrids (#2762) | not compiled: no Ed25519, X25519 or ML-KEM with Windows CNG |
| 6c8a243a | 2026-12-17 | pem.c: fail when a key file has no PEM header (#2774) | already in the tree for the memory variant (feature 051); the file variant is not called |
| c21c2cba | 2026-12-15 | sftp: resume short writes instead of resending the request (#2736) | **taken** |
| 49d44ac8 | 2026-12-14 | misc: wipe OpenSSH private-key buffers before freeing (#2766) | memory is wiped by the plug-in's own allocator (WipingFree) |
| 3bfcaac5 | 2026-12-10 | kex: prioritize `kex_methods` list item by strength (#2757) | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 41d8bb69 | 2026-12-09 | pem: reject indefinite-length DER in `pem_read_asn1_length()` (#2702) | **taken** |
| 6019f6f0 | 2026-12-09 | libgcrypt, pem: wipe temporary RSA private-key and KDF buffers on exit (#2751) | memory is wiped by the plug-in's own allocator (WipingFree) |
| abd822ee | 2026-12-08 | knownhost: fix raw key comparison in knownhost_check() (#2758) | not reached: this part is not called by the plug-in |
| cddb6a50 | 2026-12-07 | session: report banner send failures during handshake in `session_banner_send()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 5a3462b1 | 2026-12-03 | kex: defer cipher/MAC/comp swap to kex_finish on rekey (#2681) | **taken** |
| 44cd1c28 | 2026-12-01 | Use memcmp() to compare knownhosts (#2745) | not reached: agent, public key subsystem, known hosts, scp, security keys, X11 and listeners are not called by the plug-in |
| dd154670 | 2026-11-18 | sftp: clear attributes on STATUS OK reply in `sftp_fstat()` (#2729) | **taken** |
| 397ac69b | 2026-11-17 | crypto: support size_t sizes in hash (WinCNG), hmac (wolfSSL) updates | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 7be4b001 | 2026-11-10 | Eliminate redundant byte adjustments in channel.c (#2727) | **taken** |
| 441ca6df | 2026-11-10 | transport: reject packets with an empty payload (#2685) | **taken** |
| 5c95bc1f | 2026-11-10 | build: auto-detect `explicit_bzero()` in configure again | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 6125bfe5 | 2026-11-06 | sftp: reject NAME reply to SYMLINK request in `sftp_symlink()` (#2675) | **taken** |
| ba116d0e | 2026-11-06 | pem: free cipher context on invalid padding in `ssh2_pem_parse()` (#2690) | **taken** |
| b5009164 | 2026-11-06 | wincng: destroy peer public key handle in `ssh2_ecdh_gen_k()` (#2693) | already in the tree (feature 217) |
| 22bba2ef | 2026-11-06 | kex: do not match sudo KEX methods from server (#2707) | **taken** |
| 3bf32257 | 2026-11-06 | session.c: reset custom banner on partial send (#2713) | not reached: no custom banner is set |
| 020f6332 | 2026-11-04 | Use ssh2_explicit_zero for secure memory zeroing (#2715) | **taken** |
| 70864b47 | 2026-11-02 | Check for valid packet_length when using etm GHSA-949f-w9qj-9q6h, #2676 | **taken** |
| b9254798 | 2026-11-02 | sftp: fix double free after failed write in `sftp_mkdir()` (#2706) | **taken** |
| 3209951d | 2026-10-16 | userauth: free key method when `userauth_key_sign_algs()` fails | **taken** |
| 6cf2e3da | 2026-10-16 | kex: free mlkem-nistp hybrid shared secret on NEWKEYS EAGAIN | not compiled: no Ed25519, X25519 or ML-KEM with Windows CNG |
| 87a0fb35 | 2026-10-16 | userauth: free list packet on oversize methods in `userauth_list()` error path | **taken** |
| d48eaede | 2026-10-16 | transport: fix decompression check to use remote compression | not compiled: zlib is off |
| 7db5e204 | 2026-10-16 | src: prevent name clashes with POSIX functions | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| ff501d63 | 2026-10-07 | packet: keep new channel across EAGAIN in x11 and tcpip forward opens | not reached: a listener or X11 channel of the server is refused |
| d4e57803 | 2026-10-07 | comp: mitigate potential side-channel attack by disabling LZ77 in zlib compression | not compiled: zlib is off |
| 5d27ee28 | 2026-10-07 | pem: cap accepted KDF rounds in `pem_parse_data_openssh()` | **taken** |
| 826fdb28 | 2026-10-06 | kex: clear buffers holding secrets | memory is wiped by the plug-in's own allocator (WipingFree) |
| 7f28c290 | 2026-10-04 | wincng: validate Diffie-Hellman public value in `ssh2_dh_secret()` | **taken** |
| 9c731b2d | 2026-10-04 | kex: drop ML-KEM debug/trace code | not compiled: no Ed25519, X25519 or ML-KEM with Windows CNG |
| 10c374ca | 2026-10-04 | wincng: check bignum length and resize result in `wcng_bn_mod_exp()` | **taken** |
| 1f977e77 | 2026-10-02 | agent: add NULL guards to all public `libssh2_agent_*()` API functions | not reached: this part is not called by the plug-in |
| 4f2692fd | 2026-10-02 | kex: zero-pad x25519 shared secret in mlkem768x25519 | not compiled: no Ed25519, X25519 or ML-KEM with Windows CNG |
| 01d0c895 | 2026-10-02 | wincng: fix ECC private key blob allocation size | **taken** |
| 2a76dafa | 2026-09-14 | src: disable more RSA SHA1 code when unused | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 14fbba96 | 2026-09-13 | tidy-up: prefer `host key` in two words for human-readable text | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 967a24b3 | 2026-09-13 | tidy-up: miscellaneous | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 3f26c15b | 2026-09-11 | wincng: fix builds with RSA and DSA disabled | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| f216bbe3 | 2026-09-08 | wincng: normalize fixed-width DH values before mpint encoding | already in the tree (feature 217) |
| 13e1042b | 2026-09-07 | crypto: make `ssh2_bn_from_bin()` init the bignum, drop `ssh2_bn_init_from_bin()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| c3c1743a | 2026-09-07 | kex: adjust type to drop casts for `ssh2_bn_bits()` value | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 8e181e7a | 2026-09-04 | src: constify arguments where feasible | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| da8d048d | 2026-09-04 | clang-tidy: enable `readability-redundant-casting`, fix/silence findings | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 0b915eab | 2026-09-04 | clang-tidy: fix `readability-redundant-casting` findings | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| c4ae6510 | 2026-09-04 | clang-tidy: enable `readability-redundant-nested-if`, fix findings | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| b5c37a91 | 2026-09-04 | channel, packet: validate packet size received from server | **taken** |
| 9438f90a | 2026-09-03 | sftp: fix handling unexpected EOF in `sftp_packet_read()` | **taken** |
| d0a0210b | 2026-09-03 | agent: fix potential infinite loop while receiving data from SSH agent | not reached: this part is not called by the plug-in |
| 14b9d877 | 2026-09-03 | publickey: cap number of public keys in `libssh2_publickey_list_fetch()` | not reached: this part is not called by the plug-in |
| b4e6761d | 2026-09-03 | publickey: preserve list state across EAGAIN in `libssh2_publickey_list_fetch()` | not reached: agent, public key subsystem, known hosts, scp, security keys, X11 and listeners are not called by the plug-in |
| ad16eb11 | 2026-09-03 | publickey: initialize the list terminator | not reached: this part is not called by the plug-in |
| e09f8111 | 2026-09-03 | wincng: rename local private key parsing functions to share a suffix | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 4884fc61 | 2026-09-03 | scp: handle `ssh2_snprintf()` failure in `scp_send()` | not reached: agent, public key subsystem, known hosts, scp, security keys, X11 and listeners are not called by the plug-in |
| dd47304a | 2026-09-02 | knownhost: match equivalent IPv6 literals | not reached: this part is not called by the plug-in |
| c704efcc | 2026-09-02 | hostkey: implement ECDSA/RSA certificate hostkey verification | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| e655d94a | 2026-08-28 | wincng: constify static function arguments, where missing | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 5ef9591d | 2026-08-28 | crypto: propagate `session` to key alloc/free functions, switch to SSH2 allocator | the plug-in's allocator and malloc are the same heap; the mixed calls that a test can see came with 48eb7c9f |
| 48eb7c9f | 2026-08-28 | wincng: fix allow/free mismatch with `wcng_load_priv()` return buffers | **taken** |
| 9b72d033 | 2026-08-28 | crypto.h: add prototype for `ssh2_ed25519_free()` | not compiled: no Ed25519, X25519 or ML-KEM with Windows CNG |
| be937743 | 2026-08-28 | tidy-up: miscellaneous | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 47cb2605 | 2026-08-28 | openssl: pass `session` to `ssh2_ecdsa_curve_name_with_octal_new()`, use SSH2 allocators | not compiled or no change of behaviour: another crypto backend / an included table |
| 1e7ba971 | 2026-08-27 | kex, pem: use `ssh2_zero_free()` where applicable | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| a2ac6bd4 | 2026-08-27 | src: propagate `session` to replace bare allocators with SSH2 ones | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 9a0b40af | 2026-08-27 | tidy-up: version-related comments and messages | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| cdbda3cd | 2026-08-26 | sftp: free response buffer on `sftp_read()` protocol-error paths | **taken** |
| dc745585 | 2026-08-25 | src: check mingw-w64 version requirement | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| e6e88395 | 2026-08-19 | userauth: fix memory leaks in `libssh2_userauth_publickey_sk()` | not reached: security keys are not used |
| 532ba6dc | 2026-08-14 | tidy-up: miscellaneous | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 3f718eaa | 2026-08-14 | tidy-up: comment and formatting fixes | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 4dbbcf92 | 2026-08-14 | channel: add public API `libssh2_channel_has_exit_status()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 75b472cf | 2026-08-14 | session: free keyboard-interactive state in `session_free()` | **taken** |
| 0acd2f56 | 2026-08-14 | src: de-duplicate two byte swap functions into `ssh2_swap_bytes()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 0a17ea04 | 2026-08-03 | packet: fix memleak on receiving multiple `exit-signal` packets | **taken** |
| 079eeb85 | 2026-08-03 | src: disable SHA1-based hostkey methods and signatures by default, fix fallouts | the plug-in names its own algorithms |
| 7abbac4e | 2026-08-03 | src: add support for chacha20-poly130-encrypted OpenSSH key files | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 10af31dd | 2026-08-03 | transport: avoid `CRYPT_FLAG_*()` doing symbol concatenation | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 8563c383 | 2026-08-03 | build: assume POSIX `gettimeofday()` in fallback codepath, stop detecting it | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 0d998d16 | 2026-08-03 | misc: fall back to POSIX `gettimeofday()` unconditionally on non-Windows | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 694d38e3 | 2026-08-03 | misc: drop `ssh2_gettimeofday()`, no longer used | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| a43dc6d5 | 2026-08-03 | misc: replace `gettimeofday()` with `ssh2_now()` in `ssh2_deb_low()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| c97959e9 | 2026-08-03 | src: bump `ssh2_time_t`/`ssh2_timediff_t` resolution from milliseconds to microseconds | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 88dd2f0f | 2026-08-02 | userauth: enable `ssh-rsa-cert-v01@openssh.com` for all backends in `userauth_supported_key_sign_algs()`, fix tests | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| df93b283 | 2026-08-02 | userauth: drop unused session arg from `userauth_supported_key_sign_algs()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 30768b9a | 2026-08-02 | userauth: scope statics in `ssh2_userauth_plain_method()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 7cbdcfbb | 2026-08-01 | src: de-duplicate `inttypes.h` and `sys/uio.h` includes, inline comment | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| a78e2c0c | 2026-08-01 | build: assume `sys/socket.h` on non-Windows | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 24d40141 | 2026-08-01 | build: assume `sys/time.h` on non-Windows and mingw-w64 | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| f7cdcd72 | 2026-08-01 | build: assume POSIX `select()` is available | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| bc6a0c5a | 2026-07-31 | tidy-up: C and formatting nits | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 833b4851 | 2026-07-31 | src: replace banned `strto*()` number parsing with local function | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| fe1ef985 | 2026-07-31 | scp: enable 64-bit timestamp support in `libssh2_scp_recv2()` | not reached: this part is not called by the plug-in |
| b16b4e76 | 2026-07-31 | scp: delete two obsolete comments | not reached: this part is not called by the plug-in |
| 0d275121 | 2026-07-31 | sftp: fix memleak on OOM in `sftp_init()` | **taken** |
| 6f0dcc3e | 2026-07-31 | build: improve/extend clear memory API detection | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 5b74ac4b | 2026-07-30 | build: drop `CLEAR_MEMORY=NO` and `--disable-clear-memory` options | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| cf107fb7 | 2026-07-30 | version: reflect KEX-SHA1, MAC-SHA1, deprecated APIs in `libssh2_build_options()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| aa54fdd1 | 2026-07-29 | scp: drain long C-response basenames past fixed buffer | not reached: this part is not called by the plug-in |
| bf7fa4c1 | 2026-07-29 | packet: fix use-after-free of ignored extended data on eagain | **taken** |
| 566c9f2c | 2026-07-29 | misc: use `SecureZeroMemory2()` if available (Windows) | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 3e14d67d | 2026-07-29 | mac: disable SHA1-based MACs by default | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 99f93535 | 2026-07-29 | kex: disable SHA1-based methods by default | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 89fa7a94 | 2026-07-28 | pem: reduce static scope, use more `sizeof()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| e3a428b8 | 2026-07-28 | pem: fix to exactly match the legacy PEM crypt annotation header | stricter match of a header line of the user's own key file; no memory is involved |
| 7bbf17a5 | 2026-07-28 | pem, test_hostkey: replace `strlen()` on literals with `sizeof()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 9921aeff | 2026-07-28 | tidy-up: C nits | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| d0ca946d | 2026-07-27 | os400qc3: validate DH public value | not compiled or no change of behaviour: another crypto backend / an included table |
| 199a4596 | 2026-07-27 | crypto: constify `ssh2_dh_validate()` args | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| eaf7c1a0 | 2026-07-25 | packet: use `SSH2_IS_LITERAL()` macro | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 2eeae1e0 | 2026-07-25 | packet, sftp: replace `strlen()` on literals with `sizeof()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| ec12e60f | 2026-07-25 | src: make `ssh2_xor_data()` static to WinCNG | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| f4ae1d5a | 2026-07-25 | misc: make `ssh2_copy_string()` add a null-terminator | **taken** |
| 58a3e88c | 2026-07-25 | hostkey: replace `strncmp()` with `SSH2_IS_LITERAL()` to harden checks | no change of behaviour: the lengths were compared already |
| 2569543b | 2026-07-24 | tidy-up: variable name sync, comment/formatting nits | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 5cee2004 | 2026-07-24 | pem: de-duplicate two identical curve type conversions functions | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 262c97f7 | 2026-07-24 | src: fix potential OOB reads in EDCDA/ED25519 OpenSSH-formatted key parsing | **taken** |
| 74a09eb2 | 2026-07-24 | src: drop casts, constify | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| d4d068fa | 2026-07-24 | wincng: avoid pointer cast in `wcng_ecdsa_new_private_parse()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| f5856811 | 2026-07-24 | misc: optimize out an `strlen()` call in `ssh2_match_string()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 907fe84f | 2026-07-24 | misc: add non-unsigned char variant for `ssh2_get_string()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 514fe6be | 2026-07-24 | src: tidy up/fix `ssh2_base64_decode()` calls | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| a7d05f95 | 2026-07-24 | pem: avoid a pointer cast in `pem_parse_data_openssh()` (tidy-up) | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 00871543 | 2026-07-24 | packet: make `ssh2_packet_askv()` static | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 8c707ce1 | 2026-07-23 | src: make `ssh2_store_str()` accept void pointer to reduce casts | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 7b6dbf47 | 2026-07-23 | src: drop redundant casts | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| fe667c60 | 2026-07-23 | crypto: rename `ssh2_dh_is_valid()` to `ssh2_dh_validate()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 0fcb6625 | 2026-07-23 | pem: null-terminate decrypted OpenSSH key buffer to fix OOB read | **taken** |
| a4a53cc5 | 2026-07-23 | src: add `static` to const strings and tables, where missing | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 88c5fd98 | 2026-07-23 | kex: replace magic number and `strlen()` with `sizeof()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| b956943b | 2026-07-23 | kex: fix misleading error codes returned by `ssh2_kex_exchange()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 15257c08 | 2026-07-22 | crypt: fix length underflow on short chacha20-poly1305 packets | **taken** |
| 10013516 | 2026-07-22 | tidy-up: rename some args for consistency | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 12a8bda8 | 2026-07-22 | crypt: fix propagating `get_len()` error code in `ssh2_transport_read()` | **taken** |
| 2877fa64 | 2026-07-22 | transport: fix to translate low-level crypt result to LIBSSH2 error code | **taken** |
| 7bf902e5 | 2026-07-22 | pem: merge file/blob codepaths | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| c2f1a3a2 | 2026-07-22 | publickey: fix `attr` memleak on error in `libssh2_publickey_list_fetch()` | not reached: this part is not called by the plug-in |
| 3b84c15c | 2026-07-22 | pem: fix `ssh2_pem_parse_blob()` memleak in no-MD5 builds | **taken** |
| 88025fcf | 2026-07-22 | pem: sync blob argument names with rest of code | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 865c86a8 | 2026-07-22 | publickey: honor key type length in traces | not reached: this part is not called by the plug-in |
| 8bd003b8 | 2026-07-22 | src: drop method length | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| f9f273b4 | 2026-07-21 | scp: fix potentially dumping random memory to debug log in `scp_send()`/`scp_recv()` | not reached: this part is not called by the plug-in |
| 179348c6 | 2026-07-21 | tidy-up: prefer `\0` as null-terminator, drop newlines | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 84485961 | 2026-07-21 | src: make sure `method` buffers are null-terminated | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| b560cb4c | 2026-07-21 | crypto: de-duplicate/merge most file/blob codepaths | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 16879e47 | 2026-07-21 | wincng: cap private key components in `wcng_pub_privkey_file_parse()` | **taken** |
| 00986be1 | 2026-07-21 | wincng: fix NULL derefs on OOM in `wcng_pub_privkey_file_parse()` | **taken** |
| 4d4f15ba | 2026-07-21 | mbedtls, wincng: make var names consistent, drop magic numbers | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 73db1c82 | 2026-07-21 | userauth: rename method variables to match rest of code | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 27177ead | 2026-07-21 | tidy-up: miscellaneous | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 467474b8 | 2026-07-20 | userauth: drop redundant casts | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 7b18532c | 2026-07-20 | knownhost: stop determining `keylen` if passed as zero in `libssh2_knownhost_add*()` | not reached: this part is not called by the plug-in |
| 102e4448 | 2026-07-20 | knownhost: fix OOB reads in `knownhost_line_hashed()`/`knownhost_add()` | not reached: agent, public key subsystem, known hosts, scp, security keys, X11 and listeners are not called by the plug-in |
| 6a951168 | 2026-07-20 | src: rename file/blob key import/parse functions for consistency | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| a3430249 | 2026-07-19 | src: drop no-op or redundant casts (tidy-up) | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 64790f50 | 2026-07-19 | src: make `method` string a signed `char *` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| fe9442be | 2026-07-19 | userauth: merge file/blob sibling functions into `userauth_publickey()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 5b94157f | 2026-07-19 | hostkey, userauth: merge from-filename, from-memory codepaths | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 209522cb | 2026-07-19 | userauth: apply two OOB fixes to `userauth_read_blob_pubkey()` | not reached: no public key blob is passed in |
| 0c55ec6d | 2026-07-19 | src: make internal passphrase type `const char *` to match public API | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| ac3f8fe2 | 2026-07-19 | session: disable timeout when negative in `libssh2_poll()` `select` path | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 7c8d28d8 | 2026-07-19 | tidy-up: fix variable names, improve consistency, other nits | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 9c421761 | 2026-07-19 | src: use abstract internal time type, bump resolution to milliseconds | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 035d28c0 | 2026-07-19 | wincng: reuse ECDSA key loading/parsing code from `pem.c` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 504e07e9 | 2026-07-19 | hostkey: sanitize public API arguments, fix a return value on error | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| fed2d6e0 | 2026-07-19 | knownhost: fix off-by-one read in `libssh2_knownhost_readline()` | not reached: this part is not called by the plug-in |
| 17aa8b04 | 2026-07-19 | src: make internal passphrase type consistent, where missing | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 00b84caa | 2026-07-18 | tidy-up: formatting, variable name and comment nits | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 815aaf82 | 2026-07-18 | session: free kex buffers unconditionally in `libssh2_session_free()` | **taken** |
| 6fe98ab5 | 2026-07-18 | kex: fix indent in previous commit [ci skip] | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 4cb5a711 | 2026-07-18 | kex: fail early on NULL session in `libssh2_session_supported_algs()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| b705010c | 2026-07-18 | session: sanity check public API arguments | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 4c8ff933 | 2026-07-18 | keepalive: verify if `session` is non-NULL | argument check only: the plug-in never passes a NULL session |
| 7b1fdaa1 | 2026-07-18 | userauth: reset state machine to idle on fail in `userauth_password()` | not reached: the plug-in gives no password-change callback |
| af1b5019 | 2026-07-18 | userauth: keep buffer lengths consistent with pointers on fail, nearby fixes | not reached: the plug-in gives no password-change callback |
| d69ee04e | 2026-07-18 | transport: fix two memleaks on error paths in `transport_fullpacket()` | **taken** |
| 092b2829 | 2026-07-18 | sftp: reject bad readdir name counts and clear stuck dir state | **taken** |
| 42e33d81 | 2026-07-18 | transport: fix potential heap overflow on ETM decrypt | **taken** |
| edec1cce | 2026-07-18 | publickey: fix potential heap OOB reads in `publickey_init()` | not reached: this part is not called by the plug-in |
| d47298d5 | 2026-07-17 | publickey: sanitize public API input arguments | not reached: this part is not called by the plug-in |
| 3d3c7f62 | 2026-07-17 | src: fix handling `snprintf()` return values | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 1e32ae76 | 2026-07-17 | tidy-up: comment typos, parentheses, formatting | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| b758dc29 | 2026-07-17 | knownhost: fix potential off-by-one read in `libssh2_knownhost_readline()` | not reached: this part is not called by the plug-in |
| 8b278e64 | 2026-07-17 | knownhost: fix off-by-one reads in `libssh2_knownhost_get*()` | not reached: this part is not called by the plug-in |
| 580f7ad6 | 2026-07-17 | knownhost: extend public API arguments checks | not reached: this part is not called by the plug-in |
| cde2f393 | 2026-07-16 | misc: make `ssh2_snprintf()` use safe CRT functions and make it `snprintf()`-compatible | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| deefd7f6 | 2026-07-16 | windows: stop setting `_CRT_NONSTDC_NO_DEPRECATE` for MSVC | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| a8870f08 | 2026-07-16 | misc: drop `ssh2_fopen()` macro redirect on Windows | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| be18d596 | 2026-07-16 | build: assume standard `snprintf()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 73164d34 | 2026-07-15 | src: stop redefining system symbol `gettimeofday()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 454e7679 | 2026-07-15 | src: fixup namespace for local `fopen` symbols | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 0e2bc3d6 | 2026-07-15 | agent: fix unused macro compiler warnings in UWP non-unity builds | not reached: this part is not called by the plug-in |
| 8e9f1ca1 | 2026-07-15 | agent: fix to replace `TEXT()` with `_TEXT()` in CRT calls | not reached: this part is not called by the plug-in |
| 521146a4 | 2026-07-15 | src: add Unicode, long-filename, and secure `fopen()` support (Windows) | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 952fb88f | 2026-07-15 | tidy-up: `FILE *` variable names, configure warning option guard, printf mask | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 645dade3 | 2026-07-15 | version: add `Unicode:on/off` to `libssh2_build_options()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 49abb5e5 | 2026-07-15 | agent: add Unicode support, use secure `getenv()` on Windows | not reached: this part is not called by the plug-in |
| 09073098 | 2026-07-14 | agent: list supported backends in `libssh2_build_options()` | not reached: this part is not called by the plug-in |
| 80323ce4 | 2026-07-14 | agent: move similar backends next to each other (tidy up) | not reached: this part is not called by the plug-in |
| dfaa11ee | 2026-07-14 | agent: stop repurposing system symbol as an internal guard | not reached: this part is not called by the plug-in |
| 2c1ab125 | 2026-07-14 | wincng: fix potentially dangling algo handles in `ssh2_crypto_init()` | only after a failure of Windows CNG at start |
| 622f53f2 | 2026-07-14 | wincng: sync `wcng_rsa_sha_sign()` arg order with rest of code | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| adbb541a | 2026-07-14 | wincng: prefer `ssh2_ecdsa_ctx` type, where missing | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 1164743d | 2026-07-14 | tidy-up: C nits | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| efdbe8a7 | 2026-07-14 | tidy-up: variables names, comments, nits | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 41140636 | 2026-07-14 | wincng: fix leaking objects on ECDSA context OOM | **taken** |
| fe34a066 | 2026-07-14 | wincng: fix NULL deref on OOM in `ssh2_ecdsa_sign()` | **taken** |
| 81c628b8 | 2026-07-14 | wincng: initialize returned values on fail in `wcng_bn_ltob()` (tidy up) | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 9f62e275 | 2026-07-14 | wincng: return more accurate error in `ssh2_dsa_sha1_sign()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| a196a090 | 2026-07-14 | wincng: fix memleak on fail path in `ssh2_ecdsa_verify()` | **taken** |
| 0c096d1c | 2026-07-14 | wincng: `sizeof(ssh2_ecdsa_ctx)` (tidy up) | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| cd7297ff | 2026-07-14 | wincng: de-duplicate two conditionals in `ssh2_ecdsa_create_key()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| f2751aa4 | 2026-07-14 | wincng: fix another resource leak in `ssh2_ecdh_gen_k()` | already in the tree (feature 217) |
| cf8164b3 | 2026-07-14 | userauth: delete no-op code with memleaks in `libssh2_userauth_publickey_sk()` | not reached: security keys are not used |
| 42a448f0 | 2026-07-14 | userauth: protect against NULL `abstract` `libssh2_sign_sk()` | not reached: security keys are not used |
| 579cc071 | 2026-07-14 | userauth: check for NULL `session`, where missing | argument check only: the plug-in never passes a NULL session |
| 338f4e50 | 2026-07-14 | userauth: cap password length in `userauth_password()` | 32-bit wrap of a size; the plug-in is x64 only and the inputs are bounded |
| 7391a242 | 2026-07-14 | tidy-up: misc typos, syntax nits, formatting | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 4ee56c61 | 2026-07-13 | src: return `LIBSSH2_ERROR_BAD_USE` when `session == NULL` | argument check only: the plug-in never passes a NULL session |
| a6f5cc77 | 2026-07-13 | misc: fix NULL `session` derefs in `ssh2_deb()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 08bee363 | 2026-07-13 | openssl: drop no-op code from `ssh2_sk_pub_keyfilememory()` | not compiled or no change of behaviour: another crypto backend / an included table |
| 8561585d | 2026-07-11 | kex: merge two `*_curve_type()` local functions | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| c24cce92 | 2026-07-11 | crypto: sync arg name and order with rest of code in `ssh2_ecdsa_create_key()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 57f95150 | 2026-07-10 | crypto: de-duplicate `ssh2_bn_ctx*` macro stubs into `crypto.h` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 4d907bec | 2026-07-10 | crypto: tidy up bignum argument names and order | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 48933ba2 | 2026-07-10 | os400qc3, wincng: replace more `unsigned long/int` with `size_t`/`uint32_t` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 34c59acb | 2026-07-10 | crypto: make rsa context the 1st arg in `*_signv()` functions | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| db8e79fa | 2026-07-10 | packet.h: delete two orphan function prototypes | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| fa2ee2a8 | 2026-07-10 | src: bump RSA/DSA parameter sizes to `size_t` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 765d2f64 | 2026-07-09 | src: de-duplicate `ssh2_sk_pub_keyfilememory()` stubs | not reached: security keys are not used |
| b4b005f2 | 2026-07-09 | crypto, openssl: drop 4 unused private global functions | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| ca0e2dcf | 2026-07-09 | openssl: add debug traces to ML-KEM ed25519 KEX codepath [ci skip] | not compiled or no change of behaviour: another crypto backend / an included table |
| 96a51d42 | 2026-07-09 | tidy-up: argument order (cont.) | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 4c9fcf65 | 2026-07-09 | tidy-up: argument order/names, minor nits | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 00af3032 | 2026-07-08 | tidy-up: argument names, minor nits | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 559a8889 | 2026-07-08 | session: fix rare error message for `libssh2_session_callback_*()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| fcf83078 | 2026-07-08 | libgcrypt, mbedtls, openssl: validate DH public value | not compiled or no change of behaviour: another crypto backend / an included table |
| c177d6c3 | 2026-07-08 | mbedtls, openssl: make `ssh2_hmac_update()` a macro wrapper | not compiled or no change of behaviour: another crypto backend / an included table |
| 1410efad | 2026-07-08 | crypto: de-dupe `*_supported_key_sign_algs()` into `userauth.c` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| bcef4a03 | 2026-07-08 | tidy-up: fixup and reflow copyright headers | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 93096382 | 2026-07-08 | crypto: de-duplicate more declarations into `crypto.h` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| c34888e6 | 2026-07-08 | hmac: add generic `ssh2_hmac_init()`, use it | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| c44e081d | 2026-07-08 | knownhost: fix hmac context memleaks on error paths | not reached: this part is not called by the plug-in |
| b06cc668 | 2026-07-07 | src: drop interim macros for bignum functions, where applicable | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 52f9c3e6 | 2026-07-07 | hash: drop interim macros, sync up types | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 81e6f8ff | 2026-07-07 | hash: pass through context as-is in `ssh2_hash_*()` macros | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 3b5d909d | 2026-07-07 | kex: de-dupe and move hash context declarations to `kex_diffie_hellman_sha()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 775ecf7f | 2026-07-06 | hostkey: sync `hostkey_method_ssh_ecdsa_initPEM()` with siblings (tidy up) | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 9abc260f | 2026-07-06 | hostkey: fix indent after prev [ci skip] | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 90e9306b | 2026-07-06 | hostkey: drop interim `ret` variables | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 85334c92 | 2026-07-06 | hostkey: fix previous patch to `hostkey_method_ssh_dss_signv()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 64906bb6 | 2026-07-06 | kex: fix some error message strings | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| d0c7ffdc | 2026-07-06 | tidy-up: syntax nits and code layout | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 2ae297bd | 2026-07-06 | hostkey: fix error handling issues in `hostkey_method_ssh_dss_signv()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| b1307829 | 2026-07-06 | src: backtrack on NULL digest buffer support in `ssh2_hash_final()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| e006aa58 | 2026-07-06 | src: fix hash context leak on hash update fail | only after a failure inside Windows CNG; memory of one hash, no server input leads there |
| 61ea21e6 | 2026-07-06 | src: add one-shot hash function `ssh2_hash()` and use it | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 563ab4e6 | 2026-07-06 | kex: de-duplicate hash calculations in `kex_mlkem_nistp()` and `kex_ecdh_sha2_nistp()` | not compiled: no Ed25519, X25519 or ML-KEM with Windows CNG |
| 56c9bb67 | 2026-07-05 | publickey: replace magic numbers with `sizeof()` | not reached: this part is not called by the plug-in |
| 2fedc0b3 | 2026-07-05 | userauth: cap username/password more, related fixes | 32-bit wrap of a size; the plug-in is x64 only and the inputs are bounded |
| 3e765960 | 2026-07-05 | userauth: fix crash on OOM in `libssh2_userauth_publickey_sk()` | not reached: security keys are not used |
| 73256b18 | 2026-07-05 | src: cast const pointers passed to `SSH2_FREE()` with `SSH2_UNCONST()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 75c5c856 | 2026-07-05 | kex: fix `shared_secret` memleak on `EAGAIN` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 59f39e80 | 2026-07-05 | sftp: fix to return accurate libssh2 error code | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| ce152755 | 2026-07-05 | sftp: fix wrong error code passed to `ssh2_err()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| f6ddce0d | 2026-07-05 | kex: NULL check `data` in `kex_mlkem768x25519_sha256()` to match siblings | not compiled: no Ed25519, X25519 or ML-KEM with Windows CNG |
| 17469453 | 2026-07-05 | src: drop redundant casts from `ssh2_explicit_zero()` pointer args | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 71fa0004 | 2026-07-05 | userauth: fix comment nits, drop singe-instruction `{}` blocks | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 6a37f6b3 | 2026-07-05 | tidy-up: comments, messages, docs typos, whitespace nits | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| d255a8b6 | 2026-07-05 | src: move static function names to local namespace, where missing | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| b1431e26 | 2026-07-05 | sftp: avoid forward declarations by reordering functions | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 2e7c9a09 | 2026-07-05 | src: add `SSH2_SAFEFREE()` macro and use it | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| d152c13e | 2026-07-05 | mbedtls, wincng: rename `*_safe_free()` to `*_zero_free()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 5131a70a | 2026-07-05 | transport: fix potential deadlock in `ssh2_transport_send()` | **taken** |
| 7c8a170c | 2026-07-05 | publickey: cap variable-length packet element sizes | not reached: this part is not called by the plug-in |
| a0334dbe | 2026-07-04 | publickey: rework bounds checks to avoid pointer comparisons | not reached: this part is not called by the plug-in |
| 3b8d6dd2 | 2026-07-04 | publickey: flatten bounds check `if` blocks (tidy-up) | not reached: this part is not called by the plug-in |
| e3fba528 | 2026-07-04 | publickey: fix potential OOB read | not reached: this part is not called by the plug-in |
| a13bb6c7 | 2026-07-04 | publickey: fix potential OOB read in `libssh2_publickey_list_fetch()` | not reached: agent, public key subsystem, known hosts, scp, security keys, X11 and listeners are not called by the plug-in |
| 8c744ad0 | 2026-07-04 | kex: fix mismatched ECDSA private key free in ML-KEM cleanup | not compiled: no Ed25519, X25519 or ML-KEM with Windows CNG |
| db0d1073 | 2026-07-03 | crypto: tidy up names, fix compiler warnings in legacy algos | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 2673970d | 2026-07-03 | version: add `libssh2_build_options()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 5d3a28b7 | 2026-07-03 | tidy-up: miscellaneous | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 15621fa9 | 2026-07-03 | channel: fix refund bytes for DATA packets in `ssh2_channel_flush()` | **taken** |
| f6a3f774 | 2026-07-03 | channel: fix state machine in `ssh2_channel_extended_data()` | not reached: the flush it enables has nothing to flush when the plug-in sets the mode |
| ae6697a8 | 2026-07-03 | kex: fix to zero the full ML-KEM keys on cleanup | not compiled: no Ed25519, X25519 or ML-KEM with Windows CNG |
| 45041199 | 2026-07-03 | wincng: fix NULL deref on OOM in `ssh2_ecdsa_verify()` | **taken** |
| 8b5acaa9 | 2026-07-03 | wincng: fix to bail out on ECDH key export fail | **taken** |
| efb0c0c4 | 2026-07-03 | wincng: on deinit, only close ECDSA/ECDH algos if set | only after a failure of Windows CNG at start; closing no handle is refused by Windows |
| 04089b03 | 2026-07-03 | kex: propagate errors from `kex_method_ec_sha_hash_create_verify()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| b0e1b08d | 2026-07-03 | kex: hash type overhaul, use `ssh2_hash_alg` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 7fd8b99f | 2026-07-03 | kex: merge EC and EC+PQ create/verify hash functions | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 966e04f1 | 2026-07-03 | wincng: make `ssh2_wcng_hash_update()` length `size_t` (was: `ULONG`) | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 2bddd60f | 2026-07-03 | wincng: sync low-level hash return values with rest of crypto backends | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| f2b41605 | 2026-07-03 | hostkey, kex: factor out hash helper macros and dispatchers | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| bef08f38 | 2026-07-03 | crypto: unify hash macros | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 21840ddf | 2026-07-02 | sftp.c: correctly size packet length when using attrs_in (#2170) | not reached: open_ex_r is not used |
| 5e477614 | 2026-07-02 | Prevent dangling pointer by nullifying data (#2180) | already in the tree (feature 476) |
| cd6a32f6 | 2026-07-02 | tidy-up: move most static/local symbols into their own namespace | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| fcfccb10 | 2026-07-02 | wincng: fix clang-tidy warnings in ECDSA code, test in CI | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 54cb2b23 | 2026-07-02 | wincng: fix `ssh2_wcng_hash_final()` behavior after previous commit | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 542567d1 | 2026-07-01 | wincng: do not require passing digest size on hash init | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| b72f1441 | 2026-07-01 | crypto: simplify/prune single-shot hash functions and macros | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| bae63c33 | 2026-07-01 | crypto: make the caller pass the digest buffer size | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 409cbad6 | 2026-07-01 | crypto: unify hash context types into one | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| d22fcc0c | 2026-07-01 | tidy-up: miscellaneous | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 74ecd109 | 2026-06-30 | crypto: `ssh2_dh_key_pair()` reject `group_order <= 0`, where missing | **taken** |
| 926203ef | 2026-06-30 | kex: verify `ssh2_dh_secret()` success | **taken** |
| 38664f7c | 2026-06-30 | crypto: drop intermediate macros for `ssh2_dh_key_pair()`/`ssh2_dh_secret()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 1a45da5a | 2026-06-30 | agent: cap number of identities, pubkey and comment sizes | not reached: this part is not called by the plug-in |
| 15ae3030 | 2026-06-30 | agent: fix bounds checks, and potential OOB access on 32-bit `agent_list_identities()` | not reached: this part is not called by the plug-in |
| ceaa7e13 | 2026-06-30 | publickey: fix potential OOB read in `publickey_response_success()` | not reached: this part is not called by the plug-in |
| cb6b9461 | 2026-06-30 | agent: tidy up and sync up allocation error messages | not reached: this part is not called by the plug-in |
| 5e020418 | 2026-06-30 | agent: fix potential wrap in 32-bit `agent_transact_pageant()` | not reached: this part is not called by the plug-in |
| db180247 | 2026-06-30 | agent: add response caps to Windows OpenSSH and Unix backends | not reached: this part is not called by the plug-in |
| 1b3af90c | 2026-06-30 | publickey: fix leaks when `publickey_response_success()` received <8 bytes | not reached: this part is not called by the plug-in |
| 823a2286 | 2026-06-30 | transport, session: fix payload memory leak and potential double-free | **taken** |
| c0e20202 | 2026-06-30 | publickey: cap packet size in `publickey_packet_receive()` | not reached: this part is not called by the plug-in |
| 16c3c22e | 2026-06-30 | channel: fix 3 error messages | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 9ffbe62b | 2026-06-29 | channel.c: Check open_data length before accessing reason_code (#2140) | **taken** |
| b7fb9638 | 2026-06-30 | tidy-up: miscellaneous | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| d78905f6 | 2026-06-29 | pem.c: Fix incorrect line clearing (#2137) | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 34497525 | 2026-06-29 | publickey: fix potential multiplication overflow in 32-bit `libssh2_publickey_list_fetch()` | not reached: this part is not called by the plug-in |
| e3905e55 | 2026-06-29 | mbedtls: switch to PSA Crypto API for hash/digests and drbg | not compiled or no change of behaviour: another crypto backend / an included table |
| e4f8d1fb | 2026-06-29 | src: rename and tidy up digest length macros | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| a9758da4 | 2026-06-29 | publickey: fix potential arbitrary free in `libssh2_publickey_list_fetch()` (#2127) | not reached: this part is not called by the plug-in |
| e3379a5c | 2026-06-29 | sftp.c: cap readdir response size and fix window adjust overflow (#2133) | **taken** |
| 8dc705a8 | 2026-06-23 | chacha: silence `-Wuninitialized` with gcc-16+ | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 484c8b10 | 2026-06-22 | wincng: drop floating point math | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 628fb7f9 | 2026-06-21 | tidy-up: comments | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 66383004 | 2026-06-21 | misc: null-terminate `ssh2_snprintf()` output in pre-VS2015 builds | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| dcd0dbab | 2026-06-21 | build: stop redefining system symbol `snprintf` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 33f6508a | 2026-06-21 | tidy-up: drop most `{}` blocks around single-statements | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| ba90b86b | 2026-06-21 | session: fix `-Wformat-overflow` with gcc-16 | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 8eb4953c | 2026-06-21 | wincng: fix potential NULL deref in `wcng_uncompressed_point_from_publickey()` | **taken** |
| a5a2f13f | 2026-06-21 | wincng: validate argument to prevent passing NULL to `strcmp()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 12dae713 | 2026-06-20 | tidy-up: miscellaneous | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| fc4d0264 | 2026-06-20 | src: dedupe PEM header/footer macros into `crypto.h`, and use them | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 4bb40bc6 | 2026-06-20 | tidy-up: comments | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 34b45a08 | 2026-06-20 | openssl: fix server host key memleak on handshake failure | not compiled or no change of behaviour: another crypto backend / an included table |
| b171deef | 2026-06-18 | crypto: ECDSA build tidy ups | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 65a276e8 | 2026-06-17 | hostkey.c: fix ed25519-cert host key initialization (#2064) | not compiled: no Ed25519, X25519 or ML-KEM with Windows CNG |
| 343e55fe | 2026-06-16 | sftp.c: Replace LIBSSH2_ERROR_BUFFER_TOO_SMALL with LIBSSH2_ERROR_PROTO (#2067) | not wanted: the plug-in tells BUFFER_TOO_SMALL apart (a name too long, the session stays) |
| a25f69ef | 2026-06-16 | tidy-up: miscellaneous | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 3c2dc8f2 | 2026-06-16 | misc: clarify C syntax in `ssh2_store_bignum_bytes()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| f3ff0584 | 2026-06-16 | misc: assume POSIX `EWOULDBLOCK` macro is defined | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 1b9d0560 | 2026-06-16 | agent: fix NULL deref on OOM in `libssh2_agent_set_identity_path()` | not reached: this part is not called by the plug-in |
| 4433bcc2 | 2026-06-15 | agent: return error on OOM in `libssh2_agent_sign()` | not reached: this part is not called by the plug-in |
| 7db62449 | 2026-06-15 | pem: drop comparing unsigned integer with a negative range | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 25229c2c | 2026-06-15 | agent: simplify `agent_disconnect_unix()` | not reached: this part is not called by the plug-in |
| d7698703 | 2026-06-15 | misc: rename socket error variables to `sockerr` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| d14279d4 | 2026-06-15 | agent: replace literals with `LIBSSH2_ERROR_*` constants | not reached: this part is not called by the plug-in |
| ea24601c | 2026-06-15 | kex: add error strings and error codes to some failure branches | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| eb300d56 | 2026-06-15 | transport: merge two nested `if()`s | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| fef6c3cf | 2026-06-15 | transport: drop impossible `if()` branch | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| a6e07bc5 | 2026-06-15 | agent: fix bounds checks, and potential OOB access on 32-bit platforms in `agent_sign()` | not reached: this part is not called by the plug-in |
| bf33b943 | 2026-06-15 | knownhost.c: Modify null-termination check for host key line (#2053) | not reached: this part is not called by the plug-in |
| 97acf3df | 2026-06-12 | transport.c: Additional boundary checks for packet length (#2052) | **taken** |
| 41d86d3b | 2026-06-12 | src: introduce `SSH2_ERRNO()` and use it | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 787e9bfe | 2026-06-12 | session: drop `alloca()` use from `libssh2_poll()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 0391b09d | 2026-06-11 | wincng: revert recent algorithm macro setup update | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 4d60ec37 | 2026-06-11 | kex.c: check for lang_cs and lang_sc values #2016 (#2044) | **taken** |
| c9fb2cdd | 2026-06-11 | wincng: drop `hAlgChacha20` unused global placeholder | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 8e8e3fc6 | 2026-06-11 | pem: fix `readline_memory()` to detect end of input, not skip chars | already in the tree (feature 051) |
| cf4ba378 | 2026-06-11 | wincng: fix leaking `hAlgAES_ECB` handle on deinit | **taken** |
| ca43b304 | 2026-06-11 | tidy-up: miscellaneous | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 2f7f107f | 2026-06-11 | wincng: fix leaking `*secret` on error in `ssh2_ecdh_gen_k()` | **taken** |
| 25c99065 | 2026-06-11 | wincng: validate arguments in `wcng_reverse_bytes()` | **taken** |
| edab4fa3 | 2026-06-11 | wincng: replace duplicate code with `wcng_reverse_bytes()` call | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| f1d07227 | 2026-06-11 | src: dedupe OpenSSH PEM macros into `crypto.h` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 1573b75e | 2026-06-11 | session: fix primary data length in `session_disconnect()` | not reached: no language text is passed in, the length is the same |
| d328895f | 2026-06-11 | hostkey: reject zero-length inner signatures | **taken** |
| c6f897b7 | 2026-06-11 | knownhost: fix memleaks on error paths in `knownhost_add()` type SHA1 | not reached: this part is not called by the plug-in |
| 56c12e9d | 2026-06-11 | pem, wincng: fix checking for OpenSSH PEM magic string | **taken** |
| 5efc68df | 2026-06-10 | pem.c: Add additional bounds checks to read_asn1_length #2011 (#2028) | **taken** |
| 4140a13c | 2026-06-10 | tidy-up: drop stray comparisons with literal zero | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 10093bde | 2026-06-08 | tidy-up: miscellaneous | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 509eac8b | 2026-06-08 | checksrc: extend to ossfuzz, reduce scope of exceptions | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 124c68bb | 2026-06-08 | src: fix stray `fprintf()` calls, make checksrc verify | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| b90a38c1 | 2026-06-07 | tidy-up: miscellaneous | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 71a3a09a | 2026-06-07 | src: fix `-Wreserved-macro-identifier` with clang-cl | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 04ecdb22 | 2026-06-07 | build: update picky warning options, fix fallouts | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| e6625c54 | 2026-06-07 | build: improve in-source `inline` detection, drop from `./configure` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 99803822 | 2026-06-05 | tidy-up: miscellaneous | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| bb9117c8 | 2026-06-05 | wincng: drop `LIBSSH2_WINCNG_DISABLE_WINCRYPT` build option | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| bf3757b9 | 2026-06-05 | wincng: allow disabling more crypto features | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| ecf39b36 | 2026-06-05 | src: drop redundant parentheses | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 9ece2b2b | 2026-06-05 | libssh2_poll_channel_read: improve documentation on return values | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| a8dd5a2c | 2026-06-05 | crypt: fix unused static function warnings when most crypto is disabled | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| b92c8261 | 2026-06-05 | wincng: disable more DSA code with `LIBSSH2_NO_DSA` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 75e47814 | 2026-06-05 | pem: drop `ssh2_` prefix from static function | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 1d8cfa73 | 2026-06-05 | agent: avoid reserved namespace for two static functions | not reached: this part is not called by the plug-in |
| 2b2664bf | 2026-06-05 | include: add deprecated attributes where missing, related doc updates | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| c75c7a8b | 2026-06-04 | crypto: drop intermediate macros where possible | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 8ecabbcd | 2026-06-04 | src: drop stray casts for allocator results | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| f5f434c7 | 2026-06-04 | src: drop redundant `LIBSSH2_API` attribute from definitions | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 076838de | 2026-06-04 | src: shorten namespace for private functions and macros | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| e0635ab4 | 2026-06-03 | libssh2_sign_sk: add `LIBSSH2_API` attribute, document availability | not reached: security keys are not used |
| 9538c99f | 2026-06-01 | badwords: add checker script, fix issues found | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 91b0d464 | 2026-05-26 | Fix mac_method_none_init to set free_key #1951 (#1952) | not reached: the none MAC is not offered |
| f946d1e2 | 2026-05-14 | wincng: unfold `memcpy()` lines (formatting) | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 412e9df8 | 2026-05-14 | src: verify `_libssh2_store_bignum2_bytes()` success | **taken** |
| c40bcbf8 | 2026-05-14 | tidy-up: misc | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 635dd1d4 | 2026-05-13 | blowfish: drop unused macro guards | not compiled or no change of behaviour: another crypto backend / an included table |
| 1db40832 | 2026-05-13 | src: formatting (cont. 2) | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 63e59481 | 2026-05-13 | src: formatting (cont.) | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 6ffb9632 | 2026-05-13 | src: formatting | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| adc07964 | 2026-05-12 | src: drop 'libssh2' prefix from static symbols | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| a8508eb8 | 2026-05-12 | wincng: reorder functions to avoid forward declaration | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 8c9b7771 | 2026-05-12 | src: drop more leading underscores from symbols | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 4377d484 | 2026-05-12 | knownhost: delete stray space [ci skip] | not reached: this part is not called by the plug-in |
| 809a37b0 | 2026-05-12 | kex: fix typos in symbol names, comment nits | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 0aafe6a8 | 2026-05-12 | userauth: tidy up error texts | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 66d73ffe | 2026-05-11 | userauth: limit input sizes to prevent allocation size overflow | 32-bit wrap of a size; the plug-in is x64 only and the inputs are bounded |
| fdcbe4e3 | 2026-05-11 | kex: clarify buffer size using exact length (#1787) | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| e8f815d3 | 2026-05-11 | comp: check and avoid overflow in `comp_method_zlib_alloc()` | not compiled: zlib is off |
| 689b2023 | 2026-05-11 | src: drop leading underscore from internal macro constants | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 772abc7a | 2026-05-11 | REQUIREMENTS.txt: set/bump and document minimum versions | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 7dd7e626 | 2026-05-01 | src: replace typedef structs with direct struct types (cont.) | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| c07e953a | 2026-05-01 | wincng: replace typedef structs with direct struct types | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 967647c4 | 2026-05-01 | src: replace typedef structs with direct struct types | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 06e5f49f | 2026-04-30 | packet: fix bounds checks | **taken** |
| 8a9ca04d | 2026-04-30 | tidy-up: formatting (cont.) | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 1db7f023 | 2026-04-30 | tidy-up: formatting | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| b6f307dc | 2026-04-29 | tidy-up: add missing, and drop redundant parentheses | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 78aa39c6 | 2026-04-29 | userauth: formatting | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 456b9b94 | 2026-04-29 | packet: fix packet bounds check in `packet_authagent_open()` | **taken** |
| b671ac9b | 2026-04-25 | userauth: various fixes to `_libssh2_key_sign_algorithm()` (cont.) | **taken** |
| a173bd93 | 2026-04-24 | pem: `_libssh2_pem_parse()` extend error handling, limit size to 1 MiB | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 728cae43 | 2026-04-24 | userauth: fix typo in comment | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 0ca33b61 | 2026-04-24 | src: open key files in binary mode | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 99a4de92 | 2026-04-24 | src: drop unused internal `FOPEN_APPENDTEXT` macro | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| ba2a7ff9 | 2026-04-24 | userauth: various fixes to `_libssh2_key_sign_algorithm()` | **taken** |
| ea14e9a4 | 2026-04-24 | src: misc tidy-ups | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 17626857 | 2026-04-21 | packet: check `_libssh2_get_string()` return in `EXT_INFO` handler | **taken** |
| 62e97f43 | 2026-04-14 | wincng: fix indent [ci skip] | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| f8b9fc5b | 2026-04-14 | wincng.c: Additional input validation (#1860) | **taken** |
| 47a49a5c | 2026-04-14 | packet.c: check exit_signal allocation before memcpy (#1861) | **taken** |
| 590cdfe7 | 2026-04-14 | Improve bounds checking in exit-signal sig name handling (#1859) | **taken** |
| a0057aef | 2026-04-13 | Add window size bounds checking (#1848) | **taken** |
| 256d04b6 | 2026-04-13 | userauth.c: username_len bounds checking (#1858) | 32-bit wrap of a size; the plug-in is x64 only and the inputs are bounded |
| b07fef59 | 2026-04-13 | kex: fix 3 error messages | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 95d7a8b9 | 2026-04-11 | spacecheck: update, fix new issues found | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| cbf2f074 | 2026-04-11 | checksrc: update, fix new issues found | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 213335f3 | 2026-04-11 | agent: avoid reusing a macro name | not reached: this part is not called by the plug-in |
| 6e47049c | 2026-04-10 | clang-tidy: extend checks, fix fallouts | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 4aa1720b | 2026-04-10 | agent: do not store stack pointer in transaction context | not reached: this part is not called by the plug-in |
| 5fe64212 | 2026-04-10 | pem.c: replace literal with `SEEK_SET` (#1847) | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 24615d62 | 2026-04-10 | kex.c: mlkem_nistp(): fix returning error on hash calculation failures (#1846) | not compiled: no Ed25519, X25519 or ML-KEM with Windows CNG |
| 94d4a2d1 | 2026-04-09 | libssh2_poll: add deprecated attribute, drop from no-deprecated builds | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| b8b1d16d | 2026-04-08 | Reorder hostkey methods to match OpenSSH (#1831) | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| e8e6bc2c | 2026-04-08 | build: improve building in ISO and C89 modes, test in CI | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 734ec12c | 2026-04-08 | pem: drop unnecessary `wincng.h` include | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 51a14ae2 | 2026-04-08 | pem: fix formatting, C++ comment | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 141b0356 | 2026-04-06 | Add passphrase support to _libssh2_pem_parse_memory (#1746) | already in the tree (feature 051) |
| d3421aef | 2026-04-06 | kex.c: do not assume buffer ends with trailing zero (#1788) | trace text only (LIBSSH2DEBUG is off) |
| 8c22b959 | 2026-04-06 | packet.c: honor buffer length when passing to `_libssh2_debug()` (#1786) | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 785cafa5 | 2026-04-06 | channel.c: fix comment about handling of trailing zero byte (#1781) | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 3ba252e2 | 2026-04-03 | Hybrid ML-KEM KEX algorithms support with OpenSSL 3.5 (#1644) | not compiled: no Ed25519, X25519 or ML-KEM with Windows CNG |
| fe907ca4 | 2026-04-01 | kex.c, packet.c: Validate DH prime range, validate server extensions count (#1825) | **taken** |
| 39f14b87 | 2026-03-31 | transport.c: use constant time function for MAC memcmp() (#1824) | **taken** |
| 7dd4493b | 2026-03-30 | sftp: missing FREE in error condition (#1806) | **taken** |
| 83072b0e | 2026-03-06 | packet.c: Fix possible heap overflow in SSH_MSG_CHANNEL_REQUEST #1815 (#1816) | **taken** |
| 18c3a345 | 2026-03-06 | transport.c: Handle invalid etm packet padding (#1814) | **taken** |
| 7bcb223b | 2026-03-05 | comp.c: Add defensive code if src buffer is empty/null (#1813) | not compiled: zlib is off |
| 704299e9 | 2026-02-25 | knownhost.c: Fix for short hostnames (#1500) | not reached: this part is not called by the plug-in |
| 80981c76 | 2026-02-20 | channel: in channel_free, find all members in session structure with the channelpointer and free and clear those entries (#1753) | **taken** |
| f66dfc4a | 2026-02-17 | packet_queue_listener(): Update to create NULL-terminated string for shost (#1761) | not reached: no listener is made, the packet is refused |
| 2b71623a | 2026-02-13 | Fix incorrect frees on errors #1802 (#1803) | **taken** |
| 358d51bc | 2026-02-13 | transport.c: Avoid possible dubble-free (#1800) | **taken** |
| 00b17231 | 2026-02-04 | Add validation for data length and padding in pem files (#1797) | **taken** |
| ce2a7b80 | 2026-02-04 | session.c: fix heap-buffer-overflow in session_startup() (#1799) | **taken** |
| a93359ad | 2026-02-03 | packet: move size check to before size manipulation (#1704) | **taken** |
| 86301ab5 | 2026-02-03 | publickey: fix double-free by transferring ownership of receive_packet (#1699) | not reached: this part is not called by the plug-in |
| 179dbafb | 2026-01-15 | agent: replace `strncpy()` with `memcpy()` (#1785) | not reached: this part is not called by the plug-in |
| ae0a2316 | 2026-01-14 | kex: missing `free()` when random data cannot be generated (#1780) | **taken** |
| 0cb83514 | 2026-01-14 | hostkey: prefer ED25519 over ECDSA in hostkey algorithm negotiation (#1783) | not compiled: no Ed25519, X25519 or ML-KEM with Windows CNG |
| d97d8e31 | 2025-12-26 | tidy-up: parenthesis in macros | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 71804d9f | 2025-12-26 | checksrc: update, fix fallouts | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 3865eabe | 2025-12-26 | src: move outlier leading `&&` and `\|\|` to the end of lines | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| cbe7654d | 2025-12-25 | windows: drop support for Visual Studio 2008 and older | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 6e56a8bd | 2025-12-25 | tidy-up: drop duplicate newlines, fix non-ASCII chars, other formatting, check in CI | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 631e2f82 | 2025-12-19 | Fix a NULL dereference of kex->exchange_keys during key exchange. (#1763) | covered: a method without an exchange function is refused (kex.c, own wording) |
| c10cb244 | 2025-12-03 | agent: do not truncate socket path; reject (#1709) | not reached: this part is not called by the plug-in |
| 81f0203c | 2025-11-28 | userauth: fix error message for EAGAIN in public-key response (#1747) | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 8ddf3b31 | 2025-11-17 | agent: pageant backend, bound reply copy, handle missing reply (#1711) | not reached: this part is not called by the plug-in |
| 4ed26f57 | 2025-10-20 | Fix sftp_symlink when getting SSH_FXP_STATUS response (#1731) | **taken** |
| 557611f9 | 2025-10-14 | checksrc: update, update local config, fix toctou in examples | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 2dae3024 | 2025-10-10 | Update sftp_symlink to avoid out of bounds read on malformed packet #1705 (#1717) | **taken** |
| 31ec5a8b | 2025-10-09 | packet: authagent_open: fix failure packet length (#1701) | **taken** |
| 13a71451 | 2025-10-09 | Fix type mismatch in "reason code" (#1706) | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 42669040 | 2025-10-09 | Fix error code on agent recv error (#1710) | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| c3d8976c | 2025-10-07 | Remove unused kex state variable `exchange_hash` (#1713) | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| c097c681 | 2025-10-07 | Downcast packet length checks #1707 (#1714) | 32-bit wrap of a size; the plug-in is x64 only and the inputs are bounded |
| ff50682c | 2025-09-26 | Add input bounds checking to SFTP API (#1679) | 32-bit wrap of a size; the plug-in is x64 only and the inputs are bounded |
| 51b35d1b | 2025-09-15 | fix two NULL checks | **taken** |
| c3e6dbd4 | 2025-09-13 | tidy-up: fix typos found by typos-cli 1.36.2 | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| d1c0e14d | 2025-08-25 | Improve known_hosts parsing and harden _libssh2_base64_encode() (#1641) | not reached: this part is not called by the plug-in |
| 30befffe | 2025-07-21 | kex: fix DH-GEX-sha256 bignum initialization | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| cea8783e | 2025-07-21 | Fix small leak in base64_encode() with empty data #1627 (#1630) | not reached: nothing is encoded to base64 by the plug-in |
| aa4c7b5b | 2025-07-21 | Handle malformed comments in known_hosts parsing #1628 (#1629) | not reached: this part is not called by the plug-in |
| 992dafbc | 2025-07-21 | scp: fix NULL dereference in path arg of send/recv (#1625) | not reached: this part is not called by the plug-in |
| d8ae40ba | 2025-05-21 | Fixes when server/client uses encryption method with integrated MAC and the other doesn't (#1582) | **taken** |
| 9136cc76 | 2025-05-17 | agent: fix byte amount copied for method in libssh2_agent_sign | not reached: this part is not called by the plug-in |
| 72982d15 | 2025-05-07 | build: sync up picky warnings with curl, fix fallouts | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| a1a28ac9 | 2025-03-24 | clang-tidy: fix and/or silence issues found, and more | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 64fafc78 | 2025-03-24 | transport: fix formatting | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| e0681cdb | 2025-03-24 | build: drop `crypto.c` umbrella source | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| ddc4cf34 | 2025-03-24 | agent: merge `agent_win.c` into the main source | not reached: this part is not called by the plug-in |
| c03eb8d3 | 2025-03-11 | comp: use `z_const` when zlib supports it | not reached or not compiled: X11, compression |
| c090b696 | 2025-03-04 | Session null checks to quiet fuzzer (#1556) | argument check only: the plug-in never passes a NULL session |
| 1ac1ff44 | 2025-02-28 | kex.c: fix possible null pointer dereference in diffie_hellman_sha_algo() (#1508) | **taken** |
| 4beed724 | 2025-02-28 | Return error if user KEX methods are invalid #1553 (#1554) | an error code for wrong preferences; the plug-in sets fixed ones |
| 8cad398b | 2025-02-27 | _libssh2_base64_decode() handle malformed data (#1551) | **taken** |
| 2fb5803c | 2025-02-26 | Fix possible double free if key in error cases (#1550) | **taken** |
| 5cca650b | 2025-01-31 | tidy-up: prefer `#ifdef` / `#ifndef` (formatting) | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 784446b6 | 2025-01-31 | build: add support for clang-cl, add CI job | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 131480d2 | 2025-01-31 | wincng: move `_libssh2_aes_ctr_increment()` from misc, make static | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| cf3aac1a | 2025-01-31 | libssh2_base64_decode: add deprecation warning | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 70276045 | 2025-01-31 | libssh2_scp_send, libssh2_scp_send_ex: add deprecation warning | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 606c102e | 2025-01-31 | build: enable `-Wcast-qual`, fix fallouts | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 854cfa82 | 2025-01-30 | build: prepare builds for clang-cl, add cmake ossfuzz support | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 73ac65f7 | 2025-01-23 | userauth.c: fix typo from #1516 | already in the tree (feature 531) |
| 49837fd7 | 2025-01-22 | userauth.c: fix possible memory leaks #1504 (#1516) | already in the tree (feature 531) |
| 21228cff | 2024-11-15 | transport: fix indentation of comments | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| c78d54c2 | 2024-11-14 | transport: stop passing newline to the trace handler via `debugdump()` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
| 114923f1 | 2024-11-02 | tidy-up: `unsigned const char` -> `const unsigned char` | no fault fixed in the code the plug-in runs: tidying, naming, build, documentation, messages or a new function |
