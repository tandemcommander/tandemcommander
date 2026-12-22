# Fix log - 528-plugin-long-paths

## Measured (before, ea4a42b4f, Debug x64)

- `specs/494-regedt-topindex-deep/probe/topindex494_probe.ps1 -Only DEEP`: boxes per step 3, 5, 5, 5, 5, 2 (25 in all).
- `specs/380-regedt-full-path-cut/probe/regpath380_probe.ps1 -Only LONG,CJK`: "Unable to finish operation because of too long path name." for both relative paths.
- `src/common/sallistingname.h`: a folder part over 255 bytes is refused by the archive listing.
- Focus name: 525 already keeps 779 bytes (`backup3[SAL_FIND_NAME_U8]`), still by `lstrcpyn`.

## Rules for the probes of this run

- FTP / SFTP against a local server: passive mode in the probe's private configuration, a check that the program has no
  listening socket, no firewall rule added or changed (request of the session watching the batch: 527's probe made
  Windows Defender Firewall ask on the maintainer's desktop).
- `git ls-remote` of the branch-name dry run hung for minutes: the number 528 was taken from the local branches and `specs/`.

- Archives (`probe/arc528_probe.ps1 -Only *-300,*-200C`, Debug x64 at ea4a42b4f, `probe/result_before.txt`): PASS 16 (all of them
  the END rows), FAIL 24: a message at every opening, 1 of 4 files copied (UDF 0), the typed inner path refused.

## Contract review (before the code)

- An independent agent and `codex` read the first contract; `agy` had no quota. 7 MUST, 11 SHOULD, 7 NOTE of the agent, 15 of codex.
- Taken over: the limit is judged by the receiving plug-in (an archive may be listed and edited by two different ones); refusals per
  method; default bodies refuse and never call the old method; mode 1 of `CopyOrMoveFromDiskToFSEx`; a focus name that does not fit
  is no failure; `GetFullFSPath`; names of the disk enumeration for file systems keep their limit; depth limit and
  `GetLastError()` tell a refused item from low memory; sizes for two strings; clipboard and drag data; `AddCache->Path[MAX_PATH]`.
- CAB: the format keeps a member's whole name in at most 255 bytes, so a deeper member cannot exist; the plug-in is checked, no probe row.

## Measured (after, Debug x64)

| Probe | Before | After |
|---|---|---|
| 494 `-Only DEEP`, boxes per step | 3, 5, 5, 5, 5, 2 | 0, 0, 0, 0, 0, 0 |
| `arc528_probe.ps1` ZIP, 7z, TAR, disc image; 300, 1000, 5000 (image 3900), 200 CJK | PASS 16 (END rows), FAIL 24 | every row PASS (`result_after.txt`) |
| `focus528_probe.ps1` FOCUS, FOCUS-D, LONG, CJK, TOODEEP, NEWKEY, DELCUT, RENCUT, HIST | FAIL FOCUS-D, LONG, CJK, NEWKEY, DELCUT; RENCUT not reached | every row PASS |
| `srv528_probe.ps1` SFTP, FTP; 600, 3000, 200 CJK | the address is refused | every row PASS, 0 listening sockets |
| `old528_probe.ps1` 112 `regedt.spl`, `zip.spl` in the new program | - | PASS 9: they load, a longer path is refused with the message they had |
| `hostile528_probe.ps1` ZIP, TAR (PAX, GNU); 4,000, 4,001 and 30,000 folders, a name of 60,000 and of 255 characters, a device name | the program ended by a stack overflow (4,000) | every row PASS: told once, the other files unpacked, the program stays |

- Focus of a value with a 300-byte name was right already before this feature (525); the row stays as the proof *Expected* asks for.
- Probe 380 LONG, CJK expected the refusal of 112 ("too long path name"); they now open the key, which its verdict calls FAIL. The rows
  are replaced by LONG and CJK of `focus528_probe.ps1`; the old probe is not changed (it documents 380).

## Decisions on the way

- Registry Editor keeps its own limit of 512 characters of a key's whole name (`MAX_KEYNAME`): the user part it declares is what
  such a key needs in UTF-8. Deeper keys are refused with the message, as before.
- Folders does not declare more: its user part is always empty.
- Typed path into an archive: the inner path is judged by the plug-in that unpacks it, not by the length of the whole text.
- An FTP reply without an end is given up at 1 MB (`FTPREPLY_MAX_UNREAD`), handled as low memory. The first limit was 16 MB; the
  text is searched for its end from the start after every 1.5 KB, so the time grows with its square.

## Limits left

- ZIP: masks of files to pack 780 bytes, progress lines shortened. cpio: a member name over 10,000 bytes refuses the archive. CAB: 255 bytes, the
  format's own. SFTP: 32,500 bytes of paths in one request (libssh2), 128 nested folders of a transfer (139).
- FTP: the queue of an operation holds a whole path per item, so its memory grows with the square of an endless nesting; every allocation is checked.

- FTP: a reply over 1 MB (only a command like `STAT -R` typed by hand into Send FTP Command gives one) ends the connection by its timeout.
- FTP bookmarks: an initial path of 301 bytes or more is stored as `Initial Path Long`; an older version does not see it and drops it when it saves.

## Findings fixed on the way (severity 5 or less, or part of making long paths safe)

- Core: **an archive 4,000 folders deep ended the program with a stack overflow when its listing was released** (found by
  `hostile528_probe.ps1`, row D4000 END; only reachable with this feature's new limit). The listing's walks (release, flags, sizes) are
  loops over a linked list that allocates nothing; the contract tells plug-ins to walk a listing in a loop.
- Registry Editor: Delete cut a key name that did not fit and deleted another key; Quick Rename moved the whole key of the panel when the
  name did not fit; the New key / value dialogs wrote past their buffer (CRT assertion in Debug); Find left out items in deep keys.
- ZIP: heap overflows with long roots, low memory during the enumeration taken for "everything", a legacy name cut at 64 KB, a NULL file handle.
- TAR / DEB: the recursion over nested folders overflowed the stack; a leak.
- 7-Zip: Update and Delete removed the archive before the new one took its name - now `SalReplaceWithTempW`; a folder that could not
  be created was no error; a mask over 256 characters overflowed.
- Disc images: recursions over folders became loops; Rock Ridge work limited to 1 GiB.
- SFTP: F3 and download refused names of 171-255 CJK letters; a user name over 255 bytes was cut (another account's name).
- FTP: paths of operations cut at 520 bytes, the joined name of a cut path, the upload mask cut at 259 bytes, `GetFullFSPath` cut.
- Undelete: `GetDirSize` recursion.
- New Inbox item (severity 6): `sftp-link-length-of-the-reply-is-not-checked` (libssh2).

## Review

Round 1, commit e1561ea86, two independent reviewers by reading (the probes were running; neither started the program).

| Finding | Severity | Done |
|---|---|---|
| MUST: F5 from a file system of an old plug-in accepted a typed disk target of 260-519 bytes (mode 3); 112 refused it | 4 | `ParsePath` gets the old size again (`fileswna.cpp`), so the call is the one of 112. Measured (TARGET with `-Old`): the whole 112 program does **not** refuse an existing target of 386 characters either - its FTP client starts and ends with an error, no file at another place; the new program with the 112 plug-in does the same |
| `AllocSalamanderDirectory` (any thread) walked the list of plug-ins without a lock | 3 | the limit is kept in the plug-in's `CSalamanderGeneral` |
| an item of an old plug-in over the old limit: no new tab, silently | 3 | says "too long"; the three commands named in the contract |
| `targetPath` of a declared plug-in may be longer than its declaration | 2 | stated in the contract |
| a folder name of 259 bytes in an archive's root refused for an old archiver | 2 | taken again |
| the question about closing a detached file system without ":" | 1 | fixed |
| 7-Zip counts 1-2 units more than the listing | 1 | left: stricter, never cut |
| evidence: hostile archives, FTP bookmark, endless reply, Rock Ridge image without a row | 4 | rows added (`hostile528`, BOOK, ENDLESS, RR); Portables and Undelete: NOT DRIVEN (a phone, a volume with deleted files), a person check |
| SFTP, FTP: a missing path of thousands of folders is shortened by one request a folder | 3 | new Inbox item |
| an endless FTP reply is read in quadratic time up to 16 MB | 2 | the limit is 1 MB now; ENDLESS: +2 MB, "Waiting for login prompt has timed out", the program stays usable |
| SFTP counts bytes (32,500) | 2 | limit of libssh2's request; under *Limits left* |
| older versions drop a bookmark's `Initial Path Long` when they save | 2 | as every value of 525; under *Limits left* |
| Undelete: target cut to `MAX_PATH` before asking about EFS; user name over 255 bytes: wrong message; debug-only command | 1-2 | left: nothing is read, written or named by the cut text |

Round 2, commit 8b054a5e1, two fresh reviewers by reading; 13 broken variants of the pure rules, every one caught by `saltests`. **No MUST.**

| Finding | Severity | Done |
|---|---|---|
| Registry Editor, Delete in a key of 511 characters: one `WCHAR` written past the stack buffer (also before 528) | 5 | the buffer has one more; row DELMAX of `focus528_probe.ps1` |
| `result_after.txt` had no rows of two probes and a spliced block | 4 | all probes run again on the final build, the file replaced by their whole output |
| TAR put a refused name of up to 1 MiB into the message | 3 | over 1,000 bytes its middle is "..." |
| ENDLESS did not judge the memory; `hostile528` did not judge that nothing of a refused item was made | 2 | both judged |
| Quick Rename: a corrected name over 259 characters came back through the code page | 2 | `SalSetWindowTextU8` |
| an inner path of 98,301 bytes without a backslash: one byte past the buffer while it is shortened | 1 | refused as a focus name |
| wrong word in a comment of `zip.h` | 1 | fixed |
| Undelete: Browse of an image over 259 bytes refused (typed it works); LISTEN samples; quadratic escaping; an old plug-in's refusal without the path; a load error shown twice; sizes per call covered by probes only | 1-2 | left |

Round 3, the changes after round 2 (8b054a5e1..a828f1bf8), one fresh reviewer by reading. **No MUST.** ENDLESS now demands the server, the text
"timed out" and less than 8 MB; the limit of a reply typed by hand is under *Limits left*; a comment of `tar.h` corrected. The row TARGET with `-Old`
shows the same outcome as the whole 112 program, not the size given to `ParsePath` (that is by reading).

## Regressions (final build)

All rows PASS except these, each looked at:

| Probe, rows | Why |
|---|---|
| 306 PAX-PATHPART, PAX-255DIR, PAX-DEB; 321 GNU-DEEP, GNU-255DIR, COPY-DEEP | expected the folder to be left out with "(206)"; it is listed and unpacked right now - what this feature is for |
| 505 R-FLAT | fails by design since 509 (comment in the probe) |
| 337, 20 rows | the same 20 rows as `specs/505-*/probe/regress_337_main.txt`; superseded by 366 / 367 |
| 233 DLT, DLC, UPT | failed in 233's own results too (a defect of the probe, its control row fails); the folder of 304 bytes, refused then, is entered and its file sent to the right place |
| 124 czech DEFAULT | the text recognition reads the last letter of "(Výchozí)" wrong; the 112 program gives the same three readings |

- 279: 3 rows NOT DRIVEN (its OpenSSH container could not be prepared). The probe of 233 uses the active mode of FTP: the program listened for its data connections during that run (local server only,
  no firewall rule added or changed); the probes of 528 use the passive mode.
- Opening a ZIP of 100,000 files (`open481_timing.ps1`, median of 5): 1,568 ms, the 112 program 1,630 ms.
