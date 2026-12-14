# Closing report - 481-zip-dotdot-member-names
Backlog item: zip-a-member-named-with-dotdot-is-extracted-outside-target - ZIP: a member named with .. is extracted outside the target folder
Outcome: closed

## What changed

- `src/common/salzipname.h`: `SalZipCleanMemberName` (ProcessName's old text pass verbatim + feature 087's
  `SalArcCleanItemPath`: `.` / `..` components dropped, trailing dots -> `_`, device names prefixed with `_`,
  folder mark returned), `SALZIP_CLEAN_NAME_SIZE`, `SalZipMemberPathIsSafe` (contract
  `contracts/zip-member-names.md`).
- `src/plugins/zip/common.cpp` `CZipCommon::ProcessName` calls it - the listing, F3, whole-archive and panel
  unpack, test, delete and add all use the cleaned name the panel shows.
- `ZIP_NAME_BUFFER_SIZE` (3 x 64 KiB) for all seven `ProcessName` output buffers (list, extract x2, common,
  del, add): the cleaned name is never cut.
- `src/plugins/zip/extract.cpp` `ExtractSingleFile`: the joined member path is checked again; a path that is
  not clean is refused with the existing "Incorrect data format." box (Skip / Skip all / Cancel), nothing
  written. No new UI string, no plug-in interface change.
- saltests `src/saltests/zipname481_tests.inc` (`TestZipNames481`); probe `probe/zip481_probe.ps1` with fixture
  `probe/mkdotdot481.py`; timing `probe/timing481.cpp`, `probe/open481_timing.ps1`.
- `specs/087-7zip-2603-rar/contracts/item-names.md` N4: the ZIP sites added.

## Measurements (before / after, commands)

- Before (main 1a968776, `probe/result_before.txt`): Alt+F9 and panel Copy of `dotdot481.zip` wrote
  `a\escape1.txt`, `a\escape2.txt`, `a\escape3.txt` two folders above the target, then stopped at
  "Cannot create directory ...\tgt\sub\."; adding `_CON` stored it beside `CON`.
- After (`probe/result_after.txt`): 14 PASS / 0 FAIL - all 8 crafted members inside the target with their
  data (`escape1.txt`, `escape2.txt`, `x\escape3.txt`, `sub\a.txt`, `trail_`, `_CON`, `_con.txt`, `ok.txt`),
  nothing outside, no box; safe names unchanged; delete / twin delete / add keep identity.
- Negative control (main's zip.spl built in a worktree, swapped in and restored by hash):
  `probe/result_negative_main_zip.txt` 3 FAIL (UNP-DOTDOT, COPY-DOTDOT, ADD-OVER) and
  `probe/result_negative_main_zip_winnames.txt` FAIL (`CON`, `con.txt`, `trail.` created).
- Mutant (old `ProcessName` + new join check only, `probe/result_mutant_joincheck_only.txt`): the crafted
  member refused with "Incorrect data format.", nothing outside.
- Timing (SC-006): name pass +149 ns/name; opening a 100,000-member archive 1,230 ms (main) -> 1,287 /
  1,276 ms (+4%, Debug, `probe/result_open_timing_*.txt`).

Command: `powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\481-zip-dotdot-member-names\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\481-zip-dotdot-member-names\probe\zip481_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label after"`.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- `.\build.cmd` -> `BUILD SUCCEEDED`, no warnings in the changed sources. No UI string changed (no `.slt`
  refresh, no `build.cmd full` needed).
- `saltests.exe` -> `saltests: 658417 checks, 0 failed` (+87).
- Probe 14 / 0 (main's plug-in: 4 of the 7 RUN rows FAIL).

## Reviews (findings and what was done)

- Review 1: no MUST, no SHOULD. NOTEs: the fix-log's self-extractor line corrected (stub not built or
  shipped - noted only); the negative control did not reach the device-name rows on its own - row
  UNP-WINNAMES added (FAIL on main, PASS now); DEL-TWIN accepts either twin, `a/..` vs folder `a`
  collision inside the target - accepted and recorded.
- Review 2: no MUST, no SHOULD; own 3,000,000-name fuzz with `GetFullPathNameW`: 0 escapes. NOTE N1
  (severity 1, a second-focus DEL-TWIN probe row) -> Inbox (maintainer rule: a round with only severity 1-3
  findings closes the run); N2 / N3 confirm the spec.

## Owed to a person (the lines added to the release checklist)

- None added to the release checklist (every probe row was driven on the hidden desktop).
- The CHANGELOG has no `## [Unreleased]` section (the tree is prepared for 0.6.0); add this entry under the
  next release's heading:

  - **Unpacking a crafted ZIP archive could write files outside the chosen folder** (feature 481). A member
    named like `../../file` was extracted that many folders above the target - Alt+F9 as well as copying out
    of the archive panel - so a downloaded archive could create or overwrite a file elsewhere (for example
    in a Startup folder). Member names are now made safe as the 7-Zip and ISO plug-ins already do: `..` and
    `.` steps are dropped, and names Windows cannot handle get an underscore (`CON` -> `_CON`, `name.` ->
    `name_`); the panel shows these names and unpacking creates them, always inside the chosen folder.
    Archives with ordinary names unpack exactly as before.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- Review 1 NOTE 2 (severity 2, test only): the negative control did not show the device-name / trailing-dot
  rows on their own - probe row UNP-WINNAMES with fixture `winnames481.zip`.
- The probe's own DEL-TWIN check read a single member as a string (before run) - fixed before the after run.

## New Inbox items (slug - title)

- zip-probe-481-the-del-twin-row-passes-whichever-of-the-two - ZIP probe 481: the DEL-TWIN row passes
  whichever of the two twins is deleted (severity 1, source review:481)
