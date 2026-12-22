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
