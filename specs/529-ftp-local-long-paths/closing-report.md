# Closing report - 529-ftp-local-long-paths

Backlog item: ftp-local-long-paths - FTP and Renamer refuse long local paths and names
Outcome: closed

## What changed

- **FTP client**: a download into, or an upload from, a local folder whose path is longer than 259 bytes (300, 900 CJK, 3,000
  units measured) now copies, moves and deletes like any other; names up to 255 UTF-16 units, paths up to the long form's
  32,766 units with its prefix. The disk thread, the error and conflict dialogs, the data connection and the local explore keep
  the whole path on the heap; nothing is cut. A local name the server gives with characters Windows does not take (`?`, a
  trailing dot, a device name) is made valid by the same changes as before but never shortened (`src/common/salvalidname.h`);
  the automatic rename counts the room in units and shortens only the added suffix's room at a whole character.
- **Batch Rename**: new names and patterns longer than 519 bytes, subfolders walked to any depth (a loop over a heap stack - 4,100
  levels measured, no recursion), a panel folder of more than 259 units as the root, manual mode reading the real lines of the
  edit (a long line wrapped on screen is one line), a regular expression that overflows its stack reports it and the program
  lives. Long options and histories are stored under `<name> Long` registry values (rule 525); older versions keep reading the
  old names.
- The FTP automatic rename never takes error 206 of a create for a taken name: in a band just below the long form's limit Windows
  refuses the path and `GetFileAttributesW` answers 0, which read as "exists" made the numbering endless.

### CHANGELOG entry (no `[Unreleased]` section exists - for the maintainer to add)

- **FTP transfers into or out of a local folder deeper than 259 characters failed, and Batch Rename refused long names**
  (feature 529): downloads and uploads stopped with "too long path" or were left in the queue, sooner with names in Czech,
  Chinese and other scripts; Batch Rename showed "Expanded string is too large", could not read deep subfolders and did not
  open in a deep folder. Both now work up to Windows' own limits - 255 characters for a name, about 32,700 for a path - and
  never shorten a name; Batch Rename walks folders of any depth and reads a long manual-mode line as one line. Limits: View (F3)
  of an FTP file with a very long name is still refused by the program's disk cache.

## Measurements

Before on `main` 9234eae93, after on the branch, Debug x64; every command and table in `fix-log.md`.

- FTP (`probe/ftp529_probe.ps1`, local folders of 300 / 900 CJK / 3,000 units, loopback server in passive mode):
  **PASS 5 / FAIL 16 -> PASS 22 / FAIL 1** (`probe/result_ftp_before.txt`, `probe/result_ftp_after.txt`). The FAIL is VIEW,
  the core's disk cache (feature 260's byte rule) - out of scope, Inbox item. 0 listening sockets in every block.
- Batch Rename (`probe/ren529_probe.ps1`): **PASS 22 / FAIL 14 -> PASS 36 / FAIL 0** (`probe/result_ren_before.txt`,
  `probe/result_ren_after.txt`).
- The real limit measured with native calls: a file path `C:\...` is created up to 32,746 units and refused from 32,747 (error
  206); in the band below the long form's limit `GetFileAttributesW` answers 0 (review 2: 32,751..32,766 units with `\\?\`).

## Checks

- Encoding guard `--strict` TOTAL 0; path buffers, plug-in services, code-page calls 0 findings; `build.cmd` succeeded.
- `saltests`: 663,223 checks, 0 failed (`TestPathJoin529`, `TestValidName529`).
- Probes of the feature: FTP 22 / 1 (VIEW, out of scope; re-run after round 2), Batch Rename 36 / 0.
- Regressions: Batch Rename 199 (6 / 0), 206 (10 / 0), 207 (8 / 0, row long-root updated to 529's behaviour), 209 (8 / 0), 210
  (16 / 0), 254 (50 / 0); FTP 215 through `probe/ftp215_passive.ps1` (12 / 0, rows DL-LONG / UP-LONG updated: the 170-letter
  name now transfers whole, as the item asks).

## Reviews

- Second opinions: agy at its quota, codex without findings (not review rounds).
- Round 1 (independent agent): 1 MUST - the automatic rename of an invalid local name cut it at 256 bytes; fixed with
  `SalMakeValidNameNoCutU8` and probe row AUTOREN. 2 SHOULD (regression rows updated and recorded; View kept out of scope with
  an Inbox item), 4 NOTE (3 fixed, 1 kept with the reason). Re-running the probes after the fix found the endless automatic rename
  in the band below the real limit (`GetFileAttributesW` 0), fixed in the FTP loops.
- Round 2 (fresh agent): no MUST; 1 SHOULD, 4 NOTE, all severity 3 or less (the maintainer's rule: Inbox them and close). The
  core change of `SalGetFileAttributes` made after round 1 was measured a no-op (the call leaves the last error untouched in the
  band) and reverted; the loop ends by the FTP loops' exclusion of error 206 alone (probe re-run 22 / 1). The band's remaining
  false overwrite question went into the Inbox item on the real limit; a valid server name over 255 units numbered without a
  clash got its own Inbox item; a stale comment removed; the Renamer histories' trade-off for older builds kept (rule 525).

## Owed to a person

One line of `manual-checks-owed-before-the-next-release`: a real FTP server (download into and upload from a local folder of more
than 300 characters with Czech and Chinese names, the conflict dialogs there), and Batch Rename's manual mode typed and pasted with
a real keyboard and clipboard (a line longer than the edit's width). And the CHANGELOG entry above.

## Findings fixed on the way

`fix-log.md`, *Work* and *Review*: the empty-folder UNC case of the join rule (saltests), `CSourceFile`'s unchecked allocation,
the stale `REN_MAX_PATH_UNITS`, the 32-byte margin of the FTP byte guard, the endless automatic rename in the band below the real limit.

## New Inbox items

- `view-f3-of-an-ftp-file-with-a-long-name-is-refused-by-the` - View (F3) of an FTP file with a long name is refused by the core's
  disk cache (leftover:529, severity 3).
- `the-real-long-path-limit-is-lower-than-32-766-units-and` - the real long-path limit is lower than 32,766 units, and attribute
  checks read 0 as "exists" (measure:529, severity 3).
- `ftp-a-server-name-longer-than-255-characters-arrives` - FTP: a server name longer than 255 characters arrives numbered without
  a name clash (review:529, severity 2).
