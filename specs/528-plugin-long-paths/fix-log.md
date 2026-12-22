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
| `hostile528_probe.ps1` ZIP, TAR (PAX, GNU) | - | see below |

- Focus of a value with a 300-byte name was right already before this feature (525); the row stays as the proof *Expected* asks for.
- Probe 380 LONG, CJK expected the refusal of 112 ("too long path name"); they now open the key, which its verdict calls FAIL. The rows
  are replaced by LONG and CJK of `focus528_probe.ps1`; the old probe is not changed (it documents 380).

## Decisions on the way

- Registry Editor keeps its own limit of 512 characters of a key's whole name (`MAX_KEYNAME`): the user part it declares is what
  such a key needs in UTF-8. Deeper keys are refused with the message, as before.
- Folders does not declare more: its user part is always empty.
- Typed path into an archive: the inner path is judged by the plug-in that unpacks it, not by the length of the whole text.
- An FTP reply without an end is given up at 16 MB (`FTPREPLY_MAX_UNREAD`), handled as low memory.

## Limits left

- ZIP: masks of files to pack 780 bytes, progress lines shortened. cpio: a member name over 10,000 bytes refuses the archive. CAB: 255 bytes, the
  format's own. SFTP: 32,500 bytes of paths in one request (libssh2), 128 nested folders of a transfer (139).
- FTP: the queue of an operation holds a whole path per item, so its memory grows with the square of an endless nesting; every allocation is checked.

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
