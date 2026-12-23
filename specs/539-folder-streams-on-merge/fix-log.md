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

- First whole run (before the review fixes): 23 rows and LIFE PASS. FULL failed in the whole run, because the
  probe did not know the text of the "enough space on target" question; corrected, that row alone repeated on the same build: PASS.
- JUNCTION and DIFF-SKIPALL were added to the probe after the run "before": they have no "before" value.
- The question about a stream looked at in a capture (not committed): "Overwrite file: W:\tgt\D:c, 10 bytes / With file: ...\D:c, 10 bytes".

## Checks

- `build.cmd` (Debug): BUILD SUCCEEDED, exit 0. `build.cmd full release`: BUILD SUCCEEDED.
- `saltests`: 777106 checks, 0 failed (776782 before; `dirstreams539_tests.inc`).
- `python tools/check_encoding.py --strict`: TOTAL: 0 finding(s).
- No UI string was added or changed: no `.slt` refresh. T003 needed no change of `saltests.vcxproj` (it does not list `.inc` files).

## Findings fixed on the way

- A new folder skipped because of its streams counted the streams twice in the transferred size (`DoCreateDir`, the transfer
  counter is set back now). Severity 2. By reading; no probe row reads the counter.
- After *Skip* at the "streams will be lost" question of a nested folder the folder around it was still to be deleted: it lost its
  read-only attribute and an "Error Deleting" message came. The script builder leaves that delete out now. Severity 3; row FAT-NEST.

## Known limits

- After *Skip* of a nested folder's stream (decided while the operation runs) the delete of the folder around it still ends with "Error
  Deleting ... not empty" and takes its read-only attribute, as for a skipped file today. Row DIFF-SKIPN.
- A stream the user agreed to overwrite is written over in place, as a file is: *Cancel* in the middle of it does not bring the old data back.
- A stream of the moved folder that another program changes after it was compared or copied, and before the folder is deleted at the
  end of its contents, is lost with it. The same window is there for a new target folder, before this feature too.
- An added stream that another program holds open cannot be taken back after *Cancel* / *Skip*: it stays in the target (traced); the
  source is whole.
- A same-volume move prepared as one rename, whose target folder appears meanwhile, ends with the existing "error moving" question;
  the source stays whole.

## Review

- Outside helper `codex` (read-only, on b957a3fff + log): one true MUST finding. `CDirStreamMerge::Added` was set only while the
  questions were asked; *Cancel* at one of them left the later entries unset and the clean-up, which reads all, deleted the TARGET's
  own streams of those names. `DIFF-CANCEL` did not see it: its question is at the last stream. Attempt 1: the members have their
  initial values in the struct. New row DIFF-CANCELMANY (61 streams, *Cancel* at the first). On the build before the fix the row
  PASSED by luck (the memory was zero); so the probe got `-Heap` (page heap fills new memory), and with it: FAIL, 60 of the target's
  61 streams gone. After the fix: PASS with and without page heap (see below).
  The others: a stale "same data" decision, a failed taking back, a same-volume rename -> *Known limits*; "*Cancel* during an empty
  stream leaves it" - as every item finished before *Cancel*, the source is whole; `new` without a check - the program's new-handler
  (`allochan.cpp`) asks; sizes of streams of an empty folder left out by "Skip empty directories" stayed in the totals - fixed
  (severity 3, `BuildScriptDir`); progress of a source stream that cannot be read counts 0 - left (severity 1).
- Review 1 (independent agent, refute-first, 0831024cd): no MUST, no SHOULD. It ran the probe (all PASS), the rows JUNCTION and
  DIFF-SKIPALL on the build before the feature (both FAIL there) and ten rows of its own (hidden/system/read-only target, disk full at a
  replaced stream, `D.` beside `D`, `OLD`/`old`, locked streams, a denied target, a junction as the source, three levels). It did
  not see the finding above. Notes fixed: a locked stream was shown with 0 bytes in the question, now with the text used for files
  (`IDS_ERR_FILEOPEN`); the unit check now tells "ask" from "keep both" in all 64 cases; the lost read-only attribute is named in
  *Known limits*. Left: the target gets the Archive attribute (Windows sets it when a stream is written); streams of the same size
  are compared also after "All".
- After the fixes (2ac08af50): Debug and Release built, the whole probe twice on the same Release build, without and with `-Heap`: 24 rows
  and LIFE PASS both times (`probe/result_after.txt`).
- Review 2 (independent agent, refute-first, 2ac08af50): no MUST, no SHOULD, four notes of severity 1 - 2. It drove 20 rows on the build before the
  feature (16 FAIL) and on the fixed one (all PASS), and rows of its own with page heap; its row "*Yes*, then *Cancel*" shows the `Added`
  mistake too (before the fix the target's stream `c` was deleted). Taken over: its rows (`RV-*`), as it ran them. Remember: DIFF-CANCELMANY and
  RV-YESCANCEL guard this class of mistake only with `-Heap`. Left: the Archive attribute; the "streams will be lost" question comes also
  for an empty folder that "Skip empty directories" then leaves out (for a new target before this feature too).
- NOT DRIVEN: a target on a network share (no network in the sandbox); a line in the manual checks before the release.
