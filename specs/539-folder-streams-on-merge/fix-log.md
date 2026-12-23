# Fix log: 539-folder-streams-on-merge

## Measured before (6ba1117ac)

- By reading: `BuildScriptDir` looked at the source folder's streams only for a target that does not exist; for an existing one the
  "create folder" step has no `OPFL_COPY_ADS`, and the worker's "folder exists" branch in `DoCreateDir` returned without
  looking at the streams even when the flag was set (a target that appeared meanwhile).
- Probe `ads539_sbx.ps1` with the Release build in Windows Sandbox (`probe/result_before.txt`): every merge row FAIL - no question,
  streams missing in the target, source folder gone; the controls SAMEDATA, FAT-ZONE, NOSTREAM, NEW PASS. The row FAT-NEST
  said PASS by a mistake of the probe (an output of attrib.exe was taken for the verdict; its text says False); corrected.
- NTFS and streams of folders (a script with `CreateFileW`): a new stream on a read-only folder is refused (error 5), also the
  overwrite of an existing one; hidden and system folders take both; `j:s` through a junction reaches the target folder;
  names are compared without case (error 80 for `OLD` beside `old`); a name ending with ". " works with `\\?\`;
  `RemoveDirectory` succeeds for a folder that has streams.

## Decisions

- See `research.md`. The outside helper `agy` was asked about the design and answered with "quota reached" (2026-12-23); not used.
