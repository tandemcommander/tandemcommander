---
title: SFTP: defects found by the audit of libssh, OpenSSL and the transfer window
type: bug
status: in-progress
severity: 7
area: sftp
source: review:574
who: agent
created: 2027-01-01
updated: 2027-01-01
verified: 2027-01-01 5c03bf7eb
effort: L
feature: 575
related: [sftp-small-leftovers-of-the-transfer-window]
depends-on: []
reason: -
---

# SFTP: defects found by the audit of libssh, OpenSSL and the transfer window

## Problem

After features 572 (OpenSSL), 573 (libssh) and 574 (the window of a transfer) the whole was audited by three independent reviewers and the two consultants. Several defects are real. Most are older than these features. The worst can damage or lose data:

**Data**

1. *Resume* joins two different files. An older, smaller file is on the disk and the server has a newer, larger one: the question "Resume the transfer?" has *Yes* as its default and does not say that *No* means overwrite. With *Yes* the new tail is put behind the old beginning and the copy counts as done. The setting "Resume overlap (bytes)" is shown and stored, but nothing uses it. When the file on the server has become shorter than the local part, nothing is read and the old content counts as copied.
2. A server can list a name with a slash in it (`../other.txt`). Delete, Move, Change Attributes and the other operations then work on a file outside the chosen folder of the server.
3. A move of a folder from the server can remove files elsewhere on the server: when the first reading of the folder failed and a link has taken its place, the check made in 574 is passed by.
4. A local file that appears while the program waits for the server is emptied without a question, and deleted when the download fails. The same when its attributes could not be read for a moment.
5. A server with the atomic replacing rename refuses it for some other reason (a full disk, an error of the storage): the old file is then deleted and the plain rename tried. When that fails too, the target name is gone.
6. Two local files moved to a folder of the server where one name is a link to the other: the second overwrites the first, whose source is already removed.
7. Two folders of the server whose names differ only in case, moved to Windows, are merged without a word and both are removed from the server.
8. Copy and Move do not keep the date of a file, in either direction. After a move the date is lost for good.
9. A move to the server removes a local file whose alternate streams were not sent, without a word.
10. At low memory a name of the server that had to be changed for the screen is replaced by the shown name: an operation can reach another file. A selection that could not be read whole is copied in part and reported as done.

**Security and crashes**

11. The classic Diffie-Hellman exchange of libssh frees the public value of the server twice when an allocation fails: the program crashes. A server can force this exchange by offering nothing else.
12. An encrypted OpenSSH key at low memory: the key derivation works with a null context and crashes, or goes on with undefined data. The limit of the cost of a PKCS#8 key counts as kept when its parameters could not be read.
13. Secrets stay in freed memory: the private parts of RSA and ECDSA keys, the shared secret of plain Curve25519.
14. An Ed25519 key file whose public part does not belong to its private part is accepted (feature 572 asked for the check, the change to libssh lost it).
15. A server without an end: a listing that never ends fills the memory, a file that never ends fills the disk; one byte before each time-out keeps the program waiting for days.

22. Smaller defects inside libssh and at its edge: a list of the server with an empty or shortened word counts as if it named everything (`match_group`); a key renewal asked for before the login is finished repeats the words that belong only into the first exchange; an encryption that fails inside OpenSSL is not noticed by the sender; a check sum context with its key is not freed after an error; a static value of the ML-KEM code is written by two threads; a socket handle is cut to 32 bits. The local name of a server file may still be a device (`COM¹`, `CON .txt`), and the shown name, owner and link target may hold control characters and marks that turn the direction of writing (`report_exe.doc` for a program).

**What the user sees**

16. A password that has expired on the server is reported as a wrong password and ends the connection; the other ways to log in are not tried. This came with libssh.
17. View (F3) shows the copy of the first view until the program ends, also after the file has changed on the server or was uploaded again. A file that the server ended early is shown as whole.
18. The same error for each of many files: one box per file with *OK* only; the transfer cannot be stopped from it.
19. The typed target of a copy from the server is used as it is: a folder that does not exist is not offered to be made, a relative name means some folder of the process, a path of another SFTP panel is taken for a Windows path.
20. "Skip the rest" does not cover the question of resuming. The setting "Keep-alive stop after (min)" does nothing. A host key that could not be stored is reported as stored.
21. The leftovers of 574 in `sftp-small-leftovers-of-the-transfer-window` (points 1-5 there).

**Found by the last reader of the audit**

23. A local target with a path of about 248 characters or more, on a Windows that has long paths switched off (the default): no temporary file can be made beside it, so the old file is overwritten in place, and a download that fails then deletes it. Deep folders fail.
24. A download over a local file that is a symbolic link: the whole file is transferred and then refused; without a temporary file the target of the link is emptied and, after a failure, the link deleted.
25. A critical shutdown of Windows during a transfer frees the object of the file system and unloads the plug-in while its code is still on the stack.
26. Clicks made in the main window during the first half second of a transfer are handed to it after the window of the transfer has opened.
27. In libssh the result of the hash that makes the identity of the connection is not checked: after a failed allocation the login goes on with undefined bytes. The one-time key of each chacha20 packet stays on the stack.
28. The shared progress bar crashes when its size changes after its bitmap could not be made.

## Evidence

Main 32b4a7b52, read in the code unless another way is named. Numbers as in *Problem*. "Two" = found by two or more reviewers independently.

1. `src/plugins/sftp/operats.cpp` `DownloadOneFileImpl` (655-661, 742-748, 808); `dialogs.cpp` 390-398; `Config.ResumeOverlap` has no reader; `SftpDownloadWhole` in `sftputils.cpp` 383.
2. `sshlink.cpp` `ReadDir` (1276) refuses only a name that is empty, too long or has a zero; `ListDir` in `session.cpp` skips only `.` and `..`; `JoinRemote` joins. Three reviewers.
3. `operats.cpp` `DownloadDir`: the `Stat` stands only in the `else if (move)` branch (1125), not before the second listing (1099).
4. `operats.cpp` 634, 682, 724 (`CREATE_ALWAYS`), 892. Two.
5. `UploadPlaceTemp` (1745-1768) and `CSFTPSession::Rename` (`session.cpp` 1740). Decisions of 138 and 139 about servers without the extension stay.
6. `UploadOneFileImpl` 1988, 2017 (written in place through a link), `UploadFinishMove` 1932.
7. `DownloadDir` 1075-1081, 1165.
8. No `SetFileTime` in the plug-in, `SetMTime` only in Change Attributes (2975). `specs/008-*` lists it as done (T037, T038). The FTP plug-in does it (`ftp/operats5.cpp` 2569).
9. `UploadFinishMove` 1932.
10. `listing.cpp` `FillFileData` (`RealName = _strdup`, not checked) and `SFTPRealName`; `CollectPanelItems` 1241-1250.
11. `src/common/dep/libssh/src/dh_crypto.c` `ssh_dh_keypair_set_keys`, label `out:`; callers `dh.c` 383-389, `dh-gex.c` 276-281. **Measured**: 19 of 700 refused allocations end the client with C0000005 for group14 and 19 of 700 for the group exchange; 0 with the repair. Two. The memory rows of the hostile suite (`hostile_packets_server.py` 1705-1712, `MEMORY_ROWS`) have no group14 and no group exchange; there are also small leaks: `ssh_dh_set_parameters` does not free `param_bld` when `OSSL_PARAM_BLD_push_BN` fails, the group exchange fails at library allocations 249-252.
12. `src/common/dep/libssh/src/external/bcrypt_pbkdf.c` 139, 151, 160; `sshkey.cpp` `Pkcs8CostFits` (`fits = TRUE` stays when nothing was decoded). Two.
13. `pki_crypto.c` 314-324, 1351 and `libcrypto.c` 1505-1527 (`OSSL_PARAM_free` clears only its secure block, `BN_free` of the ECDSA scalar); `curve25519.c` 104. Two.
14. `pki_crypto.c` `pki_privkey_build_ed25519` checks only the lengths.
15. `ListDir` in `session.cpp` 1520-1628; the read loop in `operats.cpp` 757-808; the limits of patch 01 (`packet.c` 1429-1435, 1614-1618, `socket.c` 919-923, `channels.c` 691-695). *Cancel* works in all of them. Two.
16. libssh `packet.c` 714-716 (message 60 after a password), `sshlink.cpp` `LoginAnswer` 621 (the comment is not true), `session.cpp` 872 and 1095. **Measured** with the hostile server: "Packet filter: rejected packet (type 60)".
22. Read in the code: `match.c` 607; `kex.c` 564-582 and 899 (the flag AUTHENTICATED instead of "connected", patch 07); `libcrypto.c` `evp_cipher_encrypt`, `evp_cipher_aead_encrypt` (no result); `packet_crypt.c` 188-304; `channels.c` 962-999 (an answer to `keepalive@openssh.com` also when none is wanted); `poll.c` 172 and 282; `operats.cpp` `SanitizeLocalName` 124-156 (the core's rule in `salexactpath.h` 57-60 is complete); `sftputils.cpp` `SanitizeUTF8`, `listing.cpp` 94 and 130. Said by one reviewer and not followed to the end: `mlkem_crypto.c` 47-66; a close by force while a question of the login is open (`session.cpp` 181, 1289-1305, `fs.cpp` 1024-1051: `ConnectRunning` is not asked).
17. `fs.cpp` 1392 and 1436: the key of the cache is user, host, port and path; 1500: the end is not compared with the size. The FTP plug-in removes its entries at a refresh (`fs2.cpp` 430-450).
18. `operats.cpp` 684, 739, 798, 1955, 2068, 2153; `transfer.cpp` 195-205.
19. `fs.cpp` `CopyOrMoveFromFSEx`, mode 2; the core in `src/fileswna.cpp` 152-158.
20. `operats.cpp` 655; `dialogs.cpp` 808 and 827, `sftp.cpp` 586 and 674; `session.cpp` 1359 and `hostkeys.cpp` 84-101.
21. See that item.

Found right by all: the check of the host key before anything secret is sent, the eleven patches of libssh, random numbers, no configuration or module is read from the disk, no known vulnerability is reachable in OpenSSL 3.5.10 and libssh 0.12.2, a source is removed only after a confirmed copy, no dead end between the two threads.

Points 23-28 (main 32b4a7b52), read in the code, none of them driven yet:

23. `operats.cpp` `CLocalWidePath` (70-86) adds the `\\?\` prefix only through `SalPathWin32Alters` (`salexactpath.h`), not for the length; `SalCreateTempNextToW` passes the path on as it is; the failure leads to `CREATE_ALWAYS` (724) and `DeleteFileW` (893). The maintainer's computer has `LongPathsEnabled` = 1, so the defect does not show there: a test must look at the form of the path, or run where the setting is 0 (Windows Sandbox). The setting of the maintainer's computer is never changed.
24. `SalReplaceTargetOfLinkW` (`salsafereplace.h`, feature 399) is used by 7-Zip, ZIP and the registry editor, not by SFTP.
25. `fs.cpp` `ReleaseObject`, `CopyOrMoveFromFSEx` (`RefreshAfterOperation` after the transfer), `transfer.cpp` `EndNow` and `Serve`; `src/mainwnd3.cpp` `WM_ENDSESSION` with `ENDSESSION_CRITICAL`. The log of 574 (codex 5, N6) took it as harmless because the program ends directly after it; the main window however returns from the message. Whether the process is still alive then was not measured.
26. `transfer.cpp` `Run`, `Show` (only keys are taken out of the queue) and `HandleMessage`.
27. `kex.c` `ssh_make_sessionid` 1737-1797 (`secret_hash` comes from `malloc`, the results of `sha256` and the others are ignored); `chachapoly.c` 79 and 139.
28. `src/gui.cpp` 457 (`Bitmap->Enlarge` without the question that stands at 91, 113, 182 and 314).

Also on a resume: the size of the local file is read before the question and not again after it, and the result of `SetFilePointerEx` is not looked at (part of point 1). `CSFTPSession::SetMTime` cuts a date to 32 bits (part of point 8).

## Expected

Each point is first shown (a test, a row of a probe or of the hostile suite, or the code followed to its end), then repaired, then shown again. A point that turns out not to be a defect is recorded with the reason in `fix-log.md`.

1. Before a resume the last part before the offset (at least 4096 bytes, `ResumeOverlap` when larger) is compared on both sides. Different: the ordinary question of overwriting, through the temporary file. The question says what *No* does and its default is not the one that can damage. A server file shorter than the local part is never "copied".
2. A listed name with a slash is not taken into the listing; the log says it. No operation reaches outside the chosen folder.
3. In a move the folder is known to be a folder before either listing.
4. A target found absent is created only when it is still absent; if it is there, the ordinary question comes. Nothing the operation did not create is deleted.
5. With the atomic rename available the old file is never deleted to make room.
6. and 7. A target this operation has already written is not overwritten by another item, also through a link; two folders are not merged silently. The source of the second stays and the user is told.
8. The date of a file is kept in both directions; a server or disk that refuses it is only a line in the log.
9. The user is told before streams are lost, or the source stays.
10. Low memory never leads to another file and never to "done" with a part.
11. and 12. No refused allocation crashes: the memory rows cover group14, the group exchange and encrypted keys of every kind, and pass.
13. and 14. The named secrets are wiped; the inconsistent key file is refused with a clear text.
15. A listing and a file without an end stop with an ordinary error at a limit no real server reaches (a folder with 1,000,000 files still opens, if it does today); a waiting that gets only crumbs ends too. A real slow line (feature 573: about 40 kB/s and less) keeps working.
16. An expired password is named as such, and keyboard-interactive is tried when the server offers it.
22. Each is repaired in a patch of its own or recorded as not reachable; the display rule of names is the one the rest of the program uses, if it has one, and the name sent to the server stays as it is.
17. F3 shows the present content when size or date have changed, after an upload, rename or delete through the program and after a refresh; an early end is an error.
18. A box about a failed file has *Cancel*, which stops the transfer.
19. The core checks the typed target as for other file systems: a missing folder is offered, a mask or relative name is not misused, a target that is no Windows path is refused once.
20. Each of the three does what it says, or is removed.
21. *Expected* of that item.

The probes of 573 and 574, the whole hostile suite, `saltests`, the full builds and `translator` from scratch pass; the speed stays within 10 % in the eight cases of 574; new texts in all 11 languages.

23. A local path of any length gets the form Windows accepts without the setting; no old file is overwritten in place only because its path is long.
24. The file the link leads to is replaced safely, as in 399, or the download is refused before any data is sent; the link and its target stay whole after a failure.
25. Measured first. If code of the plug-in can run after the release, the object and the module stay until the call has returned, or nothing of them is touched.
26. A click made before the window opened does nothing in the main window during the transfer.
27. A failed hash ends the connection with an error; the one-time key is wiped. The memory rows cover it.
28. No crash; the other uses of the bar stay as they are.

## Notes

- One item and one run for all points: the maintainer ordered the audit and the repair of everything it finds (2027-01-01). Not to be split.
- Order of work: 1-10 (data), 11-15 and 22 (security, crashes), then the rest.
- Changes of the library go into files of their own in `src/common/dep/libssh/patches/` and through `tools/libssh/import_libssh.py`; the vendored tree is generated.
- `SFTP_KEX_METHODS` and the other lists of algorithms stay as they are. The order of chacha20 without the strict key exchange of an old server is a question for the maintainer, not a part of this item; neither are a "Yes to all" button, a value of the two bars for screen readers and a way to break a local read or write that hangs on a network share.
- Smaller things met by the audit that belong here as well: `architecture/02-solution-structure.md` has no row for libssh and its totals differ (the solution has 84 projects, `CLAUDE.md` says 83, `architecture/12-project-reference.md` 81); `MAX_BUF_SIZE` is still set in `src/common/dep/libssh/vcxproj/config.h` though the log of 573 says it was thrown away; `getrandom_crypto.c` takes an error of `RAND_priv_bytes` for success; `tools/sbom/sbom.py cve` lists six advisories of libssh that 0.12.2 has repaired; a key renewal started by our side has no row in the hostile suite (measured by the audit, it works).
- Older items that libssh may have settled, to be checked on the way and only reported: `sftp-closing-a-file-in-the-middle-of-a-send-loses-session`, `sftp-open-handles-of-lost-connection-leak`, `sftp-short-reply-waits-for-timeout`, `sftp-an-open-that-fails-after-an-ok-reply-hides-the-real`.
- At most two copies of the program at once in the probes, without build products in them (the disk of the maintainer's computer, 2027-01-01).

## Log

- 2027-01-01 — created (source review:574)
- 2027-01-01 — edited Notes
- 2027-01-01 — added to Problem
- 2027-01-01 — added to Evidence
- 2027-01-01 — added to Expected
- 2027-01-01 — moved to Next position 1
- 2027-01-01 — verified at 5c03bf7eb: hostile client of HEAD: 25 of 1040 refused allocations end group14 or group exchange with a crash or a leak; message 60 after a password rejected; the other points read in the code
- 2027-01-01 — run started, feature 575
