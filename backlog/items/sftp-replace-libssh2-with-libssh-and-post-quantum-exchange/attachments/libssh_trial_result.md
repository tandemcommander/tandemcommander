# libssh 0.12.2 as a replacement of libssh2 in the SFTP plug-in: trial of 2027-01-01, 12:35 - 12:50

Snapshot of the run's files (OpenSSL 3.5.10 static libraries, libssh2 tree, probes): 12:35. All servers on loopback. Nothing was written to
the repository or to the run's folder. "Code" = read, not run. Client: `libssh_trial_client.c` beside this file.

## 1. Source and licence

| | |
|---|---|
| Release | 0.12.2, 2026-07-28 (newest on the site today) |
| Archive | https://www.libssh.org/files/0.12/libssh-0.12.2.tar.xz |
| SHA-256 | 49560f677d96e3706a904ac2de1116e25f3680937d51e5c92198fcba4a1c1e9f |
| Signature | good: 88A2 28D8 9B07 C2C7 7D0C 7809 03D5 DF8C FDD3 E8E7; the key came from the same site, not certified another way |
| Licence of the 71 compiled files | 65 LGPL-2.1, 2 BSD (blowfish, match), 1 ISC (bcrypt_pbkdf), 3 public domain (chacha, poly1305, sntrup761) |
| With GPLv3 or later, static | fits: LGPL 2.1 clause 3 lets a copy be used under the GPL 2 or any later version; clause 17 allows OpenSSL (Apache-2.0 fits GPLv3 anyway) |

## 2. Build (MSVC v143 x64, static)

- Compiles and links against the run's trimmed OpenSSL at /W3, Debug and Release. No change in libssh's sources.
- CMake was used once to obtain `config.h` and `libssh_version.h`; those two are stored, users need no CMake. 71 `.c` files, 63,152 lines
  (libssh2 with the run's backend: 27 files, 32,462 lines).
- To be supplied by us: `openssl/ecdh.h` and `ecdsa.h` (one line each, missing in the trimmed headers; without them CMake silently switches
  elliptic curves off and the build fails); other object names for two pairs of files with the same name.
- OpenSSL needs no more parts switched on: libssh uses its own ChaCha20-Poly1305 when OpenSSL has none.
- Warnings: 26x C4267, 9x C4244 (size_t to int), 4x C4146, 2x C4996, 5x C4129. C4129 is a real defect of libssh's CMake on Windows: the path
  `"C:\ProgramData/ssh/..."` in config.h loses its backslash and becomes relative to the current folder of C:. A config.h of our own avoids it.
- Release program with /LTCG: libssh 2,764,800 bytes, libssh2 2,664,448 bytes (+100 KB; the two test clients differ a little).

## 3. Matrix of the run (paramiko 5.0.0): 31 of 32

| Failure | Whose |
|---|---|
| key-rsa-no-sig-algs | libssh: without the server's `server-sig-algs` message it knows only ssh-rsa (SHA-1) for an RSA key and, as we forbid that, refuses |
| (host-rsa-and-ed25519 failed in the first run) | my client printed the name of the key type, not of the algorithm; corrected |

## 4. Hostile server

685 rows in the snapshot, 630 usable unchanged on the server side. Left out 55: memory refusals 37, MAC failures 8, keepalive seams 5,
late receive 2, MAC lists 2, read limit 1. Debug CRT, every block of libssh before an inaccessible page. 52 s.

| Result | Rows | What |
|---|---|---|
| as expected | 581 | |
| **crash, bad free, read or write past a block** | **0** | |
| leak | 3 | `sftp_open`, invalid handle message: the message is not freed (sftp.c, after `parse_handle_msg`) |
| hang | 2 | a key file with 2^31 or 2^32-1 bcrypt rounds: no limit in libssh, not interruptible |
| refused, but only at the time-out | 22 | empty packets, malformed login and channel messages, 40,000-byte packets (libssh allows 256 KB), a renewal without a common MAC |
| accepted though wrong | 3 | a service answer with another name or a false length, a false length of an SFTP extension. Harmless |
| no time-out where one was expected | 7 | 3: silence of 5 s with a limit of 4 s during an upload; 4: a server that stops reading during an upload |
| closing not waited for | 2 | libssh ends at once; good for us |
| a correct server refused | 6 | 3: RSA without `server-sig-algs`; 2: one answer arriving for longer than the time-out; 1: the test server was too strict (passes 3 of 3 with that corrected) |
| a question only libssh2 asks | 4 | the test wants an unsigned request before the signature; no defect |

- Refused as they must be: DH f = 0, 1, p, p+1 and (rows added) p-1, in group 14 and group exchange; groups under 2048 bits; wrong, short and
  long ECDSA and Ed25519 signatures; wrong tags and MACs; short AES-GCM lengths; a message smuggled into a strict key exchange (row added).
- Upload to a server that stops reading: limit 4 s, error after **28.2 s**. Each waiting request uses up the time-out again.
- The run's libssh2 had 667 of 687 rows at 12:30; its rows are judged by exact libssh2 codes, so the totals are not comparable.

## 5. What the plug-in needs

| Need | libssh | |
|---|---|---|
| Own socket | supported, different | SSH_OPTIONS_FD. libssh then owns and closes it, and switches it back to blocking (socket.c, `ssh_socket_set_blocking` in the poll callback) |
| Cancel from another thread | as today | `shutdown()` does not wake it (4.0 s of 4 s), `closesocket()` does (1.0 s) but libssh closes the handle again. **libssh2 is the same: cancel after 1 s, return after 4.0 s** |
| Time-outs | different | one for the session; per message, not per silence; multiplied in an upload; a time-out gives error code 0 and no text |
| Non-blocking | partly | login and `sftp_aio_*` yes (code); stat, open, mkdir and the like only blocking |
| Keepalive | missing in a client build | `ssh_send_keepalive` is in server.c; `ssh_send_ignore` is public but gets no answer. A few lines |
| Host key: blob, SHA-256, own store | supported | `ssh_get_server_publickey`, `ssh_pki_export_pubkey_base64` (code), `ssh_get_publickey_hash` (run) |
| Algorithm lists and order | supported | SSH_OPTIONS_KEY_EXCHANGE, CIPHERS, HMAC, HOSTKEYS, PUBLICKEY_ACCEPTED_TYPES |
| Key from memory with passphrase | supported | `ssh_pki_import_privkey_base64`; a wrong and a missing passphrase fail before anything is sent. No .ppk, as today |
| Keyboard-interactive | supported | run |
| Login in several steps | supported | SSH_AUTH_PARTIAL (code; not run) |
| stat, readdir, setstat, symlink, readlink, unlink, above 4 GB | supported | run against OpenSSH 9.6: 5 GB offset, UTF-8 name, mode, time, owner |
| **Rename that must not overwrite** | **missing** | `sftp_rename` always uses posix-rename when the server has it: an existing file was replaced without a word (run). The plug-in's `Rename(..., replace = FALSE)` relies on the opposite. Needs a patch |
| Open flags (create new, append, truncate) | supported | O_EXCL, O_APPEND, O_TRUNC (code) |
| Pipelined transfer | supported | `sftp_aio_*`, the program keeps the window itself |
| Wiping of secrets | different | no allocator hook; key and packet buffers are wiped by libssh. A forced header can redirect malloc and free of its sources (done here for the guard) |
| Nothing read unasked | with options | PROCESS_CONFIG off; known_hosts is read for the host key order unless both paths lead nowhere ("NUL"); the home folder is asked for |
| Unload | supported | `ssh_init` / `ssh_finalize` by hand in a static build; afterwards 0 blocks of libssh and of OpenSSL left |
| Several sessions in threads | not measured | |

## 6. SHA-1

With our list: never (0 signatures in 630 rows). Also with libssh's own default list an RSA key was refused without `server-sig-algs`; ssh-rsa is not
in the default. The price is row key-rsa-no-sig-algs: servers that know rsa-sha2 but do not announce it are lost for RSA keys. The plug-in of
feature 572 reaches them. Also a patch (pki.c, `ssh_key_type_to_hash`).

## 7. Post-quantum and a real server

- mlkem768x25519-sha256: login, listing, an upload with two renewals: pass. Damaged, short, long, empty answers and a zero X25519 value: refused.
  The peer was the Python test server with the ML-KEM of `cryptography` 49.0; OpenSSH 10.2 (Git for Windows) completed the same exchange with it.
  libssh directly against an OpenSSH **server** with ML-KEM: not measured, none on this machine.
- OpenSSH 9.6p1 (Ubuntu in WSL, loopback), Ed25519 key, 200 MB, chacha20-poly1305, two rounds:

| | libssh | libssh2 of the run |
|---|---|---|
| upload | 2.19 s, 3.30 s | 2.53 s, 2.99 s |
| download | 1.11 s, 1.39 s | 1.16 s, 1.19 s |

Equal within the noise. A connection with long delay was not measured.

## 8. Security record

Releases: 0.11.2 2025-06-24, 0.11.3 2025-09-09, 0.12.0 and 0.11.4 2026-02-10, 0.12.1 and 0.11.5 2026-07-21, 0.12.2 2026-07-28. 26 CVEs in two
years. Those that concern a client like ours:

| CVE | What | Fixed in |
|---|---|---|
| 2026-59847 (6.5) | AES-GCM with OpenSSL: the tag was not really checked, data could be changed on the way; since 0.9.0 | 0.12.1 |
| 2026-59850 (4.3) | use after free on a closed channel | 0.12.1 |
| 2026-59848 (3.7) | memory used up by answers nobody asked for | 0.12.1 |
| 2026-59843 (6.5) | endless loop with packet size 0 | announced for 0.12.1, really in 0.12.2, a week later |
| 2026-0968 (3.1) | read past a buffer in a listing line | 0.11.4 |
| 2025-14821 (7.8) | configuration read from C:\etc on Windows | 0.11.4 |
| 2025-5372, 2025-5987 (4.5) | key derivation and ChaCha20 errors not noticed | 0.11.2 |
| 2025-8114 (4.7), 2025-8277 (3.1) | NULL pointer, leak in the key exchange | 0.11.3 |

The rest: server, SCP, GSSAPI, ProxyCommand, certificates, key export, configuration. Time from report to release: not in the advisories, not measured.

## 9. Size of the change in the plug-in (estimate from the code)

| | |
|---|---|
| Rewritten | `session.cpp` (69 of 2,302 lines call libssh2, 42 functions, in nearly every method of the connection), `session.h` (types), `sshalgs.h` |
| Adapted | `sftputils.*` (error numbers of a dead connection), transfer loops of `operats.cpp` (window of requests), `keyload.cpp` (limit of bcrypt rounds), project files, SBOM, licences |
| Unchanged | `hostkeys.cpp`, dialogs, texts |
| Local patches in libssh | about five: rename without overwriting, RSA without `server-sig-algs`, keepalive, a wait that can be cancelled and limited, the leak |
| Stays from 572 | OpenSSL project and import tool, host key order, key file rules and texts, the matrix, the server side of the hostile tests, SBOM work |
| Thrown away | the new `openssl.c` of libssh2 (1,723 lines), patches in userauth.c, transport.c, mac.c, earlier local fixes of libssh2, the client side of the hostile tests |

## Found on the way, in today's plug-in

`CSFTPSession::RequestCancel` (session.cpp, about line 795) says that `shutdown()` wakes a waiting call. It did not with libssh2 (4.0 s of a 4 s limit), nor with
bare `select` and `WSAPoll`: a cancelled operation would wait for the operation time-out, 30 s by default. Measured with the test client, not in the program.

## Not measured

An OpenSSH server with ML-KEM; connections with long delay or loss; several sessions in threads; a login in several steps; memory refusals and MAC
failures (45 rows); compression; time from report to release; the plug-in itself with libssh; ARM64; how many servers in use do not announce
`server-sig-algs`.
