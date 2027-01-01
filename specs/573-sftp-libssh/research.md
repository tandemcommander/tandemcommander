# Research - 573-sftp-libssh

What was measured is in [fix-log.md](fix-log.md); here are the decisions and why.

## 1. One layer of our own over the library: `sshlink.cpp`

**Decision**: the plug-in's session (`session.cpp`) keeps its interface and talks to a new class `CSshLink`; only this class and `sshkey.cpp` know libssh.
**Why**: libssh2 was called from 3 files with its types and error numbers in 9. The waiting, the cancel, the time-out and the end of a connection are one rule now in one place, and
the test programs run exactly the code of the plug-in instead of a copy of its logic.
**Instead of**: calling libssh from `session.cpp` (the rule of waiting would be spread over 40 functions again, and could be tested only in the program).

## 2. The SFTP protocol is our own, over a channel of the library

**Decision**: `sftp.c`, `sftp_aio.c`, `sftp_common.c` of the library are not compiled. `CSshLink` has its own client of SFTP version 3.

Why not the library's with patches. What was found in them, each reachable in our use:

| In the library | What it does to us |
|---|---|
| `sftp_aio_*`: one offset for all requests sent ahead | after a short answer (any server may give one) the following parts are at the wrong place: a damaged download |
| `sftp_packet_read` asks for as much memory as the length field says, up to 256 MB | a hostile server |
| `sftp_mkdir` sends a hidden `lstat` after a failure | the server's reason is lost; the plug-in tells the user about the reason |
| `sftp_packet_write` can be partial and counts as success | data that were never sent are taken for stored |
| `sftp_init` takes any version the server says | later messages are read in a wrong format |
| a directory line (`longname`) with few words fails the whole listing | servers that are not OpenSSH |
| a request whose answer nobody wants any more stays in the queue, or its late answer is an error | the cancel that keeps the connection (FR-008) is impossible |
| `sftp_rename` chooses the replacing rename by itself | FR-007 |
| leaks in `sftp_init`, `sftp_mkdir` on the ways of failure | FR-014 |

That would be patches in every function we use, in 5,214 lines. Our part is about 800 lines (requests and answers 400, files and folders 400) for 17 calls of one version of one
protocol; it holds the three things the plug-in needs and the library has not: answers in any order, forgetting a request, and a server's status for every failure.

**Cost at an update of the library**: none for SFTP - it uses `ssh_channel_read_nonblocking`, `ssh_channel_write`, `ssh_channel_window_size` of the public interface and four
functions declared in internal headers (`ssh_handle_packets`, `ssh_global_request`, `ssh_key_get_signature_algorithm`, and the memory functions that are ours); a changed
declaration is an error of the linker or a failing suite. The protocol itself does not change any more (version 3, 2001).

## 3. Our patches of the library: eight, small, each with what fails without it

| Patch | Lines | Where |
|---|---|---|
| 01-wait | +139 -6 | `poll.c`, `session.c`, `socket.c`, `packet.c`, `client.c` |
| 02-errors | +169 -18 | `packet.c`, `packet_cb.c`, `messages.c`, `channels.c`, `auth.c`, `session.c` |
| 03-socket | +2 -2 | `options.c` |
| 04-rsa | +36 | `pki.c`, `packet_cb.c` |
| 05-no-files | +6 | `kex.c`, `session.c` |
| 06-lock | +5 -34 | `winlocks.c`, `init.c` |
| 07-renewal | +5 -3 | `kex.c`, `packet.c` |
| 08-memory | +21 -9 | `client.c`, `libcrypto.c`, `pki_crypto.c` |

They are files beside the sources; `tools/libssh/import_libssh.py` applies them to the release, so an update is: a new archive, one command, and a look at each patch that does not
apply. For comparison: in libssh2 one file of 1,720 lines was rewritten and 14 others carried changes that existed only as the state of the tree.

**Instead of** a fork or `#ifdef`s in the sources: nobody could say any more what is ours.

Which parts are not patched although something was found there, because nothing of ours reaches them: `connect.c` (we connect ourselves), `agent.c`, `ssh_event_*`, `channel_accept`,
`getpass.c`, `config.c`, `sntrup761.c`, GSSAPI, the server side.

## 4. Waiting, cancel, time-out

**Decision**: a patched `ssh_handle_packets` waits at most 50 ms, then asks a function of the link. The link decides: nothing happened for the user's time-out → the end; the user
cancels → 700 ms more for an answer, whatever the server sends, then the end. A link that has ended once answers everything at once with its first reason.
**What counts as going on**: data of the channel, a further part of a packet, bytes the server takes from us (not messages without meaning). The library counts, the link compares.
**Why not a thread that closes the socket** (as 572 did): the number of a closed socket may belong to another connection the next moment; and it cannot give the 0.7 s.

Who cancels: in the connect dialog its button (the worker thread asks the session); in an operation the wait window of the main program and the caller's own cancel.

## 5. Key files

**Decision**: `sshkey.cpp` opens the file itself and hands the library a plain key. Reasons, all of them met in tests: the library counts the passphrase as many times as the file says;
it fails on an OpenSSH file with an AEAD cipher; with no passphrase function OpenSSL would ask at a console; its only answer is "no", while the plug-in must know whether another
passphrase could help. The limits of 572 are checked on the same bytes that are decrypted then.

## 6. Names of the algorithms, trust

The lists are those of 572 with `mlkem768x25519-sha256` in front of the exchanges (`sshalgs.h`). The order of host key types stays, so a server whose key 0.8.0 stored is asked for that
type again. The library's name for the kind that is missing is turned into the texts of 564. It offers nothing we do not name.

## 7. The findings of the two outside consultants on the plan

They read the plan of a first draft and the library (agy 8 topics, codex 19). All were checked in the code:

| Finding | Result |
|---|---|
| cancel by `shutdown` from another thread, grace of 0.7 s | true: decision 4 |
| who owns the socket | true: one owner at a time (fix-log, attempt 1) |
| `SSH_OPTIONS_FD` cuts the number of the socket | true: patch 03 |
| waits that do not pass through `ssh_handle_packets` (DNS, agent, `channel_accept`, `ssh_event`) | true, none of them called by us |
| time-out 0 or "infinite" is replaced by 10 s | true: the library's own time-outs are not used, patch 01 |
| sending from inside the wait function | true: the link only compares numbers there |
| progress by messages without meaning | true: they do not count (rows `*-busy`) |
| making every logged oddity fatal would end good sessions | true: patch 02 names the places one by one; unknown extensions, channel requests, late answers of keepalives stay harmless |
| another host key at a renewal | checked by patch 02 (`renewal-with-another-host-key`) |
| `sftp*.c`: offsets, partial writes, abandoned requests, hidden requests, memory | true: decision 2 |
| RSA with SHA-256 as the second try; telling "announced nothing" from "announced only SHA-1" | true: patch 04 and `LoginKey` |
| `known_hosts`, identities, `%d` | true: patch 05 |
| `DeleteCriticalSection` of the initialization | true: patch 06 |
| memory of OpenSSL is not that of the library | true and harmless: each side frees its own; OpenSSL clears secrets itself |
| user names with a backslash are refused by an option of the library | true: the name is given to the login calls, not as an option |
| memory: `realloc` with a smaller size keeps the block | on purpose, buffers only grow and are cleared when freed |
| aborts in `ssh_buffer_pack` | only on a mistake of the caller in the library itself; no input reaches it |

## 8. What the post-quantum exchange gives

It protects a recording of today's connection against a later quantum computer. It does not change the login or the server's key, which use the signatures of today. The texts for users
say exactly this.
