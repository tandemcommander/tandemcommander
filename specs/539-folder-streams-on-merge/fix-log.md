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

## Measured after (6ba1117ac + this feature)

- Probe, Release build, Windows Sandbox (`probe/result_after.txt`): 23 rows and LIFE PASS. FULL failed in the whole run, because the
  probe did not know the text of the "enough space on target" question; corrected, that row alone repeated on the same build: PASS.
- JUNCTION and DIFF-SKIPALL were added to the probe after the run "before": they have no "before" value.
- The question about a stream looked at in a capture (not committed): "Overwrite file: W:\tgt\D:c, 10 bytes / With file: ...\D:c, 10 bytes".

## Checks

- `build.cmd` (Debug): BUILD SUCCEEDED, exit 0. `build.cmd full release`: BUILD SUCCEEDED.
- `saltests`: 776978 checks, 0 failed (776782 before; `dirstreams539_tests.inc`).
- `python tools/check_encoding.py --strict`: TOTAL: 0 finding(s).
- No UI string was added or changed: no `.slt` refresh. T003 needed no change of `saltests.vcxproj` (it does not list `.inc` files).

## Findings fixed on the way

- A new folder skipped because of its streams counted the streams twice in the transferred size (`DoCreateDir`, the transfer
  counter is set back now). Severity 2. By reading; no probe row reads the counter.
- After *Skip* at the "streams will be lost" question of a nested folder the folder around it was still to be deleted: it lost its
  read-only attribute and an "Error Deleting" message came. The script builder leaves that delete out now. Severity 3; row FAT-NEST.

## Known limits

- After *Skip* of a nested folder's stream (decided while the operation runs) the delete of the folder around it still ends with "Error
  Deleting ... not empty", as for a skipped file today. Row DIFF-SKIPN.
- A stream the user agreed to overwrite is written over in place, as a file is: *Cancel* in the middle of it does not bring the old data back.
