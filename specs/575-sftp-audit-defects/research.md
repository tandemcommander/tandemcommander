# Research and design - feature 575

Numbers in brackets are points of the item. What was measured is in `fix-log.md`.

## Data

**R1 Resume [1].** *Decision*: `DownloadOneFileImpl` opens the local file for reading and writing without cutting it, takes its size from the handle, reads the last
`min(size, max(4096, ResumeOverlap))` bytes from both sides and compares. Equal: the question; its text says what *Yes* (continue), *No* (overwrite the whole file) and
*Cancel* (leave it) do; default *Cancel*. Not equal, an error of reading, or the size changed: the ordinary question. *No* goes the ordinary way through a temporary file.
"Skip all" covers the question. At the end the size must be at least the server's; a file that ended before the offset is an error. The position in the file is checked.
*Alternatives*: a check sum of the whole part (reads everything again; the item asks for the last part); no resume at all (takes a feature away).

**R2 Names [2].** `CSshLink::ReadDir` answers a name with `/` as "not taken"; `ListDir` counts and logs it. `.` and `..` as today. A backslash is an ordinary character there.

**R3 Folder or link [3].** In a move `lstat` stands before each listing whose result leads to a removal. A listing that failed the first time is not trusted later.
Between `lstat` and `READDIR` the protocol leaves a gap nobody can close; each entry is removed by its name inside the folder, as the server resolves it. Said in the log.

**R4 Absent target [4].** `GetFileAttributesW` says absent only for FILE_NOT_FOUND / PATH_NOT_FOUND; any other failure is an error that is told. Absent: `CREATE_NEW`; if the file
exists now, back to the question. `created` is true only after a `CREATE_NEW` of ours, and only then a failure deletes.

**R5 Atomic rename [5].** The second way (delete, rename) only for a server that does not announce `posix-rename@openssh.com`, or answers it with OP_UNSUPPORTED. Any other refusal:
the old file stays, the sent file is removed, the user is told.

**R6 Two to one target [6, 7].** *Decision*: the operation keeps the identity of what it has written: on the server the real path of the folder (one REALPATH for a folder that existed
before; joined for a new one) and the name, for a target that is a link (`lstat`) the real path of it; on the disk the file identity (volume, 128-bit number), which covers links, hard links
and case. A second writer of the same target is left out with a text, its source stays. A folder on the disk: the identity of every folder the operation entered or made for a remote folder; a second
remote folder there is left out whole. A file that only differs in case on the disk is found by the same way.
*Alternatives*: compare names without case (wrong on a case-sensitive folder of Windows, misses links).

**R7 Dates [8].** Download: `SetFileTime` on the open handle before it is closed. Upload: `FSETSTAT` with ACMODTIME goes out after the last write, in front of `CLOSE`; its refusal is a log
line. After an upload in place the same. Out of 1970-2106: left out.

**R8 Streams [9].** Before a local source is removed its streams are listed (`FindFirstStreamW` through the helper of `src/common`); any that count: a question with the names, *Yes* removes, *No* keeps.
The same for a folder. An error of the listing other than "this volume has none" counts as "has streams".

**R9 Low memory [10].** `FillFileData` fails when the real name cannot be kept; `ListCurrentPath` then gives the panel nothing and says why; `SFTPRealName` gives NULL instead of a shown name;
`CollectPanelItems` returns BOOL and every caller ends with the text about memory.

## Library (one patch each)

| Patch | Point | What |
|---|---|---|
| 12-dh | 11 | the two numbers belong to the key pair only after success; no double free, no leak; the context and the parameters are checked; the received blob of the group exchange is freed |
| 13-bcrypt | 12 | a context that is NULL and every failed hash end with an error |
| 14-secrets | 13, 27 | private numbers of RSA / ECDSA are cleared when freed, also inside `OSSL_PARAM`; the secret of Curve25519 and the one-time key of Poly1305 wiped |
| 15-ed25519 | 14 | the public half is computed from the private one and compared |
| 16-password | 16 | message 60 in answer to a password is taken, counts as refused and can be asked for |
| 17-match | 22 | an empty or shortened word matches nothing |
| 18-first-kex | 22 | `ext-info-c` and the strict words only in the first exchange |
| 19-encrypt | 22, 27 | a failed encryption, MAC or hash ends the connection; no context with a key stays |
| 20-small | 22 | no answer to a keep-alive that wants none; the socket is not cut; the ML-KEM values are not static-written; an error of random numbers is an error |

15 (Ed25519): the same check stands in `sshkey.cpp` for a clear text; the patch is the last line.

**R10 No end [15].** Listing: 5,000,000 entries or 2 GB of names. File: twice its size or size and 1 GB, whichever is more; 256 GB when no size is known. Waiting: `OnWait` starts the
time again only while the exchange has brought at least 100 bytes a second since the wait began, looked at after the first time-out.

## The rest

**R11 Password [16].** New result "expired"; the session tries keyboard-interactive when it is offered; if nothing logs in, the text names the expiry.

**R12 View [17].** The name in the cache carries size, date and a number of the session that grows with every change made through the program and every refresh; the older entries are
removed. The size received must be at least the size listed when the file was opened (a growing file is fine); less is an error.

**R13 Cancel in boxes [18].** The boxes of a failed file in a transfer are `MB_OKCANCEL`; *Cancel* sets the cancel of the operation. At the last or only file *Cancel* does no harm.

**R14 Typed target [19].** Mode 2 returns FALSE with `cancelOrHandlePath = TRUE`, as the core offers it: the core parses, offers the folder, calls mode 3, or 4 after an error.

**R15 [20].** The control leaves the dialog; `Trust` is asked for its result.

**R16 Leftovers [21].** As in the item `sftp-small-leftovers-of-the-transfer-window`; point 5 stays as decided.

**R17 Names on the screen [22].** C0, DEL, C1, marks of direction and zero-width characters are shown as U+FFFD; joiners (U+200C, U+200D) stay, they are part of ordinary words.
The local name follows `SalComponentWin32Alters` of `salexactpath.h`: a name Windows would read otherwise is given in its exact form, a device gets `_`.

**R18 Long path [23].** `CLocalWidePath` always asks for the exact form when the path is altered or has 240 units or more.

**R19 Link as target [24].** `SalReplaceTargetOfLinkW` gives the file behind before anything is sent; a link that leads nowhere or to a folder is refused before the transfer.

**R20 End of Windows [25].** Measured first: the message is sent during a transfer.

**R21 Clicks [26].** `Show` takes mouse messages of the main window out of the queue as it does with keys, before the window is enabled and shown.

**R22 Bar [28].** The question of the other four places.

## What the two consultants found in this plan (read in the code, 2027-01-01)

Taken over:

- [1] After the overlap was read, requests for the next parts are on the way and `Seek` is ignored: the overlap is read through a file of its own, which is closed
  before the question; the local file is closed as well, so that *No* can replace it. After *Yes* both are opened again and the size is compared with the one before the question.
  `SftpDownloadWhole` alone takes "the server ended below the offset" for whole: the offset must not be above the size of the server at the end.
- [4] What was created is deleted through the open handle, never by its name afterwards. The ways "in place" (no temporary file can be made) stay, but only after the user agreed to overwrite.
- [5] A server that lets write but not rename: writing in place stays as today (it deletes nothing).
- [6] On a target that exists, names are compared without case too; a server may not tell the two apart. `RealPath` answers TRUE with the input when it fails: the identity uses a way that says so.
- [8] The date of a selected file travels with the selection; for a link it is that of the file behind it.
- [10] `SFTPRealName` may be NULL: every caller is changed (fs.cpp, operats.cpp).
- [15] The limits count every entry that comes, also the ones left out, inside `ReadDir`. Progress is counted in bytes of the socket, not in events.
- [17] The number in the name of the cache belongs to the process, not to one session; `ChangeOwner` raises it too. The size of a link is that of the file behind it.
- [18] The boxes that do not go through `ShowPathErrorBox` get *Cancel* as well.
- [20] `Trust` makes the new texts before it frees the old ones.
- [24] `SalReplaceTargetOfLinkW` gives a plain path: it is made exact again. Attributes and size of a link are those of the file behind it.
- [25] `WM_ENDSESSION` comes while the plug-in is on the stack: the core does not release it then (`AlreadyInPlugin`), and a transfer is cut in the middle when Windows kills the process.
- Library: results of the ciphers in `pki_container_openssh.c`; `rc < 0` after `EVP_PKEY_todata`; `strstr` among the login methods; `*modulus` freed and kept; the state of the session after a failed encryption;
  a context with a key after a failed setting of GCM; the outer public half of an Ed25519 file.

Not taken over:

- ML-KEM statics in FIPS mode: this build has no FIPS provider. `strstr` for the words of the strict exchange in a list of the server: part of the patch for the methods.
- The date set again after `CLOSE` for servers that change it while closing: a round trip for each file; a server that does it keeps today's state. Recorded as a limit.
- A check sum of the whole part before a resume: the item asks for the last part. Recorded as a limit.
- Names like `CON.txt`: on Windows 11 they are ordinary names; with the exact form they can be written and deleted, and the program protects them since 542 / 575 where another program is given the path.
