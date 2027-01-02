# Fix log - feature 575

## Before (main 5c03bf7eb, 2027-01-01)

- [11] `build_client.cmd hostile_packets`, then every one of 1040 allocations refused once during an exchange with `diffie-hellman-group14-sha256` and with the
  group exchange: **25 fail** - C0000005 (e.g. group14, OpenSSL allocations 455-469) and leaks (e.g. 339, 341, 361, 363).
- [16] row `password-change` of the hostile suite: `STAGE login fail -13`, "Packet filter: rejected packet (type 60)".
- The other points: read in the code to their end; the rows that show them are listed below with their results before and after.

## Work


### Library and link (T003-T005, T016, T018)

Rows of `hostile_packets_server.py` (new ones in `ROWS_575` and at the end of `MEMORY_ROWS`), client `hostile_packets.cpp`.

| Point | Before | After |
|---|---|---|
| 11, 27 | 25 of 1040 exchanges with one refused allocation crash or leak | 1,040 of 1,040; in the suite 1,050 rows `diffie-hellman-...` |
| 12 | `Pkcs8CostFits` began with "fits": a cost that could not be read was not checked | `key-costly-*` (4,000,000,000 rounds, every allocation refused once): always refused at once |
| 13 | private numbers in blocks given back by OpenSSL (`decode_der2key.c:339`, `decode_spki2typespki.c:92`, `asn1_lib.c:367`, `decode_pem2der.c:266`, and the parameters of libssh) | rows `key-secret-*`: none; the plug-in gives OpenSSL an allocator that wipes what is freed (`SshWipeOpenSSLMemory`) |
| 14 | an Ed25519 file with foreign halves was accepted and signed | rows `key-halves-*`: refused before anything is sent, with its own result |
| 15 | a listing without an end filled the memory; crumbs kept every wait alive | `endless-*`: an error at 5,000,000 entries (also empty names), 1,000,000 entries pass; `crumbs-*`: the time-out after four time-outs; `slow-line-4k` works |
| 16 | `password-change`: the connection ended (-13) | refused (-18), `PasswordExpired`, the questions of the server go on over the same connection |
| 2 | `../other` came out of `ReadDir` | `readdir-name-with-slash*`: left out and counted |
| 8 | no date was sent | `upload-date*`: the date goes out between the last write and the close, a refusal or no answer costs nothing |
| 22 | words of the first exchange in a renewal before the login; the beginning of a word matched; `notpassword` was "password"; an answer to a keep-alive that wants none | `renewal-*` (also started by our side), `kex-word-*`, `auth-list-other-words`, `keepalive-without-answer` |

Found on the way and repaired:

- `pki_sign_data` of libssh wiped as many bytes as OpenSSL had left in the length after an error: a crash at four refused allocations of an ECDSA signature (rows `key-ec-*-key-openssl-memory-*`). Patch `19-results`.

Found on the way, left: OpenSSL 3.5.10 keeps the lock of its store of decoders when an entry of 24 bytes cannot be allocated (`decoder_pkey.c`, after `lh_DECODER_CACHE_ENTRY_insert`); the next
reading of a PKCS#8 file then waits for ever. The tree of OpenSSL is the release without a change, so it stays; the suite knows the place by the refused block and nothing else.
A failed `EVP_EncryptUpdate` cannot be caused from outside; that its result now ends the connection was read (`packet_crypt.c`, `packet.c` *never send what was not encrypted*).

### The plug-in (T007-T015, T017, T019-T029)

Rows of `probe/sftp575_probe.ps1`: the portable edition on the hidden desktop against `probe/server575.py`, a server in memory that can be told what to do wrong. *Before* = the plug-in of
5c03bf7eb (feature 574) in the same program. The first negative control by mistake ran with the program of 573: MOVE-SWAPPED passed there and so showed the mistake; the whole was repeated with 574.

| Point | Row | Before | After |
|---|---|---|---|
| 1 | RESUME-SAME, RESUME-OTHER | *Yes* was the default; an older local file and the tail of a newer one became one file | offered only when the last 4,096 bytes (or the overlap of the settings) are the same, compared again after the answer; the default is *Cancel*, *No* says "overwrite" |
| 2 | SLASH | `x_.._.._evil.txt` was asked for and stored | left out, counted in the log |
| 3 | MOVE-SWAPPED | `/other/keep1.txt`, `keep2.txt` of another folder were moved away | "The path is not a directory"; nothing touched |
| 4 | APPEARED | a local file that appeared while the server opened the file was overwritten without a question | the question comes; the file stays |
| 5 | RENAME-REFUSED | the old file on the server was gone | it stays whole |
| 6 | UP-SAME, UP-FOLD | the first of two moved files was lost on both sides | the second is skipped with its reason and stays here |
| 7 | TWO-DIRS | `Dir` and `dir` became one folder and both left the server | the second is skipped with its reason |
| 8 | DATE-DOWN, DATE-UP, DATE-REFUSED | the time of the copy | the date of the file, both ways, also 2096; before 1970 nothing is sent; a server that refuses costs nothing |
| 9 | STREAMS-NO, STREAMS-YES | a source with a stream `note` was deleted without a word | asked, with the names of the streams; `Zone.Identifier` is not asked about |
| 10 | read (`fs.cpp`, `listing.cpp`, `operats.cpp`) | the shown name took the place of a real name that did not fit into memory | no name, no operation; a listing with a missing entry fails whole |
| 15 | harness `TestMostOfFile`, `endless-*`, `crumbs-*` | no limit | at most twice the size that was told (at least 1 GB more; 256 GB for an unknown size) |
| 16 | `password-expired*`, `password-change*` | wrong password, connection ended | its own text; the other ways to log in go on |
| 17 | VIEW, VIEW-EARLY | one reading for ever; half a file shown as whole | read again after a change or a refresh, not for the same content; half a file is refused |
| 18 | STOP-ERRORS | 8 files, 8 boxes | *Cancel* in the first box ends the transfer |
| 19 | TARGET-MISSING, TARGET-RELATIVE | every file failed with an error of its own; `some` was a folder of the process | the folder is offered to be made; a relative name is refused and the dialog comes again |
| 20 | SKIP-REST; read | resuming was asked about after "skip the rest"; a dead setting; "stored" for a key that was not | silent; the setting is gone from the dialog (its value stays in the registry); said |
| 21 | STOP-MOVE, READING; read | a box about the source after a stop; the window silent while it read folders | no box; 18 different numbers of folders in two seconds |
| 22 | harness `TestRemoteName575`, `key-*`, `kex-word-*`, `renewal-*` | `COM¹`, `CON .txt` and marks of direction went through | a safe name; control characters and marks of direction are shown as `_` |
| 23 | `saltests` `TestLongPath575` | no temporary file beside a path over 248 characters | the exact form from 236 characters on; only a path that needs it changes its form |
| 24 | LINK, LINK-FAILED | error 1464 after the whole transfer | the file behind the link is replaced, the link stays; a failure leaves both |
| 26 | CLICK | the active panel changed after the window had opened | clicks of that half second are thrown away |
| 28 | read (`gui.cpp`, `WM_SIZE`) | use of a bitmap that was not made | checked; the bitmap is freed |

Not a defect: **25**. During a transfer the program counts as busy (`SalamanderBusy`, `AlreadyInPlugin`), so a critical end of Windows takes the way `endAfterCleanup`: `WM_ENDSESSION` returns without
releasing the plug-in. Row END-OF-WINDOWS sends both messages in the middle of a transfer: answers 1 and 0, the program lives and the transfer ends whole. The same holds for a forced close while a
question of the login is open.

Decided, no change: the percent of the whole counts bytes and files as 574 decided; the date of a folder is not kept (the item speaks of files).

From the notes of the item: a renewal started by our side has rows (`renewal-by-client*`); `MAX_BUF_SIZE` stays in `config.h`, with its reason (see *The speed*); `getrandom_crypto.c` tells its error (patch 20-small); the counts of the
projects are 84 in all three documents; the six advisories of libssh are assessed in `tools/sbom/components.json`.

Older items the library may have settled (only reported, they stay in the backlog): see the closing report.

### Negative control of the library

The client of 5c03bf7eb (worktree, its own libraries) against today's `hostile_packets_server.py`: FAIL on `readdir-name-with-slash*`, `endless-listing*`, all five `crumbs-*`, `password-change`, `password-expired*`,
`renewal-in-password-login`, `kex-word-*`, `auth-list-other-words`, `key-halves-*` (not `-right`), `kex-strict-word-in-renewal`, `keepalive-without-answer`.

### The consultants on the finished change

codex (12 findings), each checked in the code:

| # | Finding | Result |
|---|---|---|
| 10 | a long listing over a slow line ends with the time-out: what `ReadDir` brings was not counted | **right, made by this feature**; row `slow-listing` (20 parts, half a second each, time-out 1 s): 450 of 1,000 names before, all after |
| 2 | a program saves the local file again between its upload and its removal by a move | repaired: size and date are compared first; row UP-CHANGED |
| 3 | the same on the server with a content of the same length | repaired: the date counts too; row DOWN-CHANGED |
| 4 | a link takes the place of a folder while the folders below it are read | repaired: asked again after the reading |
| 5 | another file on the server while the question of resuming waits | repaired: compared again after the answer |
| 7 | low memory and a local name with half a surrogate: a similar name | repaired: refused |
| 8 | a partial file is removed by name where the handle cannot do it | repaired: only when it is still the same file |
| 11 | the shared secret stays in the buffer of the identity of the connection | repaired: patch 14-secrets |
| 1 | a server that does not tell the kind of an entry: a link is not noticed | repaired: the real path is asked then |
| 6 | no temporary file can be made and the download fails: the old content is gone | decided in 139 and here: the user agreed to replace it, the file is not removed any more and the message says it is not complete |
| 9 | two local folders, one a link to the other on the server: they merge | nothing is lost: files of one name are refused (UP-FOLD), the others are all there; a folder that is a link is the choice of the user of the server |
| 12 | two buffers leak when the two banners cannot be packed | cannot happen: they fit into the first 512 bytes of the buffer, nothing is allocated |

agy (7 findings):

| # | Finding | Result |
|---|---|---|
| 1 | a quick beginning of a file pays for hours of crumbs after it | **right**: each four time-outs of waiting are counted for themselves now; row `crumbs-after-much` (30 kB, then a byte every 0.3 s, time-out 1 s): no end before, 11 s after |
| 2 | a double free in `pki_key_to_blob` for a private key | cannot happen here: only the export of a private key goes there, and nothing in the plug-in exports one |
| 3 | the plug-in's object freed by a forced close during a transfer or a login | the known question of point 25: the core does not do it while the plug-in is on the stack |
| 4 | another file on the server at the moment of resuming | compared again after the answer (finding 5 of codex); what changes during the reading itself is not seen, as in any copy |
| 5 | `//server/share/new` is not offered to be made | repaired: both kinds of slashes |
| 6 | parts of the one-time key stay on the stack inside `poly1305_auth` and `chacha_encrypt_bytes` | left: the key itself is wiped, the registers and locals of the two functions are overwritten by the next packet |
| 7 | a small leak at low memory in `CRemoteWritten::Note` | repaired |

### Translations

14 texts are new or changed (ids 132, 134-139, 141-147), the label *Keep-alive stop* is gone. The refresh reported 14 gaps for each language; DeepL translated 17,472 characters, 11 answers failed the check of the
variables and ends of lines and were written by hand. The quota of DeepL is used up: a further change of a text needs a pin in `ui-overrides.json`. 35 labels and buttons got more room in the languages that need it.

### Checks before the review (program of 7a7aa1176)

| Check | Result |
|---|---|
| `sftp575_probe.ps1`, program of 574 | 22 of 26 rows FAIL |
| `sftp575_probe.ps1`, new program | 28 of 28 rows PASS |
| hostile suite: plain, two ETM variants, memory | 809 / 809, 269 / 269 twice, 8,318 / 8,318 |
| unit harness | 307 / 307 |
| `saltests` | 801,893 checks, 0 failed |
| `matrix572.py`, `openssh573.py`, `openssh564.py --mb 20` | 50 / 50, 18 / 18, 101 / 101 |
| `sftp573_probe.ps1` | 0 failed |
| `sftp574_probe.ps1` | 1 failed: RESUME. Its local part held other bytes than the file on the server, and since point 1 that is not continued but asked about as another file. The row now takes the real beginning of the file: PASS |
| `import_libssh.py --check`, `test_sbom`, `sbom check`, `test_translate_fit.py`, `slt --verify`, `check_encoding.py --strict` | 0 findings |
| `build.cmd full`, `build.cmd portable`, `translator.vcxproj` Release Win32 from scratch | built |

### Review 1 (independent, refute-first): 2 MUST, 2 SHOULD, 3 NOTE; no loss of data

| # | Finding | Repair | Shown by |
|---|---|---|---|
| M1 | a question of the server with an end of line in it (`"Password:\n"`) was not known as the one for the password any more: the cleaning for the screen came before the one that knows ends of lines | the text goes to `SalSshKbdCleanText` as it came; that one drops what cannot be seen itself | row PROMPT (three forms of the question) |
| M2 | F3 on a file whose name is no UTF-8 failed: the name in the cache was made of its bytes | the name is converted first | row VIEW-BYTES |
| S1 | size and date of a chosen file came from the panel: for a file changed since then the new content got the old date, and a move never removed the source | `Open` asks about the file just before it opens it, in one go, so it costs no time | row OLD-LISTING; suite rows `open-now*` (7) |
| S2 | while the close of an upload was waited for, the confirmed writes did not count: a healthy slow line was given up after four time-outs | the writes are taken while the close is waited for | suite row `upload-slow-close` (given up after 8.2 s before) |
| N1 | a link that took the place of a folder since the listing: *Delete* emptied the folder behind it | the folder is asked about with `lstat` first; the same for *Change Permissions* and *Change Owner* with subfolders | rows DELETE-SWAPPED, CHMOD-SWAPPED |
| N2 | *Copy full name* on `..` gave nothing | the folder above is given | read in the code; the clipboard is not driven on the hidden desktop |
| N3 | words: two for one thing in Slovak and Romanian | one word for a folder in the whole module, in seven languages (Czech, French, German, Hungarian, Romanian, Slovak, Spanish) | the texts read |

### The speed

The eight cases of 574 against the program of 574. The first run: *200 MB down, fast* 1,319 ms against 1,172 ms, the other seven within 3 % or faster. The same with the programs exchanged and in five rounds, so no chance.
The time lay in the reading alone (marks in `DownloadOneFileImpl`: 1,270 of 1,274 ms), the allocator that wipes was not it (the same without it), and the connection without the program had it too (`link_load speed`:
181-210 MB/s before, 170-173 after). The cause was `MAX_BUF_SIZE`: the item says it is set though the log of 573 says it was thrown away, and this feature had removed it. The log of 573 means a patch; the setting lets
one read take 64 kB in place of 4. It is back, with its reason in `config.h`: 1,174 ms against 1,172 ms, up 2,454 against 2,403 ms.

### Review 2 (independent, refute-first, of the whole and of the repairs): no MUST, 2 SHOULD, 3 NOTE

| # | Finding | Repair | Shown by |
|---|---|---|---|
| S1 (4) | made by the repair of review 1: a file of the server that becomes shorter than the local part after the answer *Yes* counted as copied | the size told at the opening is compared with the local part | row RESUME-CUT |
| S2 (4) | older: a folder whose name is no UTF-8 could not be downloaded, a file of such a name got another local name than in View | the local name is made as in View | row NAME-BYTES |
| N1 (2) | *Change Permissions* with a date still changed the date of the folder behind the link | nothing more is done with such an item | read; row CHMOD-SWAPPED |
| N2 (1) | "not a directory" also when the server refused the question | the reason of the server is shown | read |
| N3 (1) | at the close of a file that was read only in part, the data still coming did not count | they count | read; suite rows of the stopped and closed downloads |

### Checks after the reviews

| Check | Result |
|---|---|
| hostile suite: plain, two ETM variants, memory | 817 / 817, 277 / 277 twice, 8,318 / 8,318. The memory rows used up the ports of Windows once when they ran right after the others; the script waits for a free one now |

### Review 3 (only the repairs of review 2): no MUST, no SHOULD, 3 NOTE of severity 1-2, nothing changed

- A server that lists permissions but refuses `LSTAT` cannot have the mode or the owner of a folder changed any more: it fails closed and says so; no such server is known.
- No memory for the name of a local file is told as "too long" (the item is skipped, its source stays), as before.
- The last answer of a listing that was left early counts twice in the wait for its close: a little more patience, nothing else.
