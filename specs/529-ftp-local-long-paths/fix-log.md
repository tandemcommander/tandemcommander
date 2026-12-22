# Fix log - 529 ftp-local-long-paths

From backlog item `ftp-local-long-paths` (severity 3, effort L, area ftp); it absorbed the items
`renamer-long-new-name-limits` and `renamer-the-new-name-field-holds-only-519-bytes-of-a-typed` and
carries over the stopped run `282-renamer-long-new-name` (record in `carried-282/`).

## Maintainer decisions

1. Lengths follow Windows (UTF-16 units, the limit Windows has at that place) - binding.
2. One feature, never split - binding.
3. Ten attempts / ten reviews - procedure, not followed as a decision; the batch's own instructions
   set the same limits.

*Expected* is read with decision 1 applied: "names up to the file system's limit" = 255 units, a
path up to the long-path form's 32,766 units with its prefix.

## Measured before (main 9234eae93, Debug x64)

- `probe/ftp529_probe.ps1` -> `probe/result_ftp_before.txt`: **PASS 5 / FAIL 16**. Local folder of
  300 / 900 (CJK) / 3,000 units: DOWN 0 of 3, UP 0 of 3, MOVEUP 0 of 2 for each; END "Queue still
  contains unfinished FTP operations"; VIEW refused by the core's disk cache ("The resulting
  filename is too long", feature 260, out of scope); EDGE-FIT not copied; EDGE-OVER refused (PASS);
  LISTEN 0 listening sockets (passive mode, loopback only).
- `probe/ren529_probe.ps1` -> `probe/result_ren_before.txt`: **PASS 22 / FAIL 14** (RUN rows: 4 of
  18 pass - deep-guard, re-deep, man-wrap and short-ctl pass on main only because main refuses
  early). Long new names "Expanded string is too large."; subfolder items "Unable to read directory
  because of too long path name"; pat-long / pat-replace refused by the fields; root-deep: the
  dialog does not open.

## Work

### The shared rule (T003, T004)

`src/common/salpathfits.h` gained `SalPathJoinUnitsU8` (units of folder + the backslash
`SalPathAppend` adds + name; one leading backslash of the name dropped only when the folder is not
empty), `SalPathJoinFitsU8` (the joined path against 32,766 units less the prefix of the long form:
4 for a drive, 6 for UNC, 0 for `\\?\`; the prefix is the folder's, the name's when the folder is
empty), `SalPathNameRoomU8` (min(255, what is left after the folder)), `SalUtf16UnitsU8Len` and
`SalPathExtendedPrefixUnitsU8`. Checks in `src/saltests/lp529_tests.inc` (`TestPathJoin529`).

- Attempt 1 failed one check (`lp529_tests.inc(70)`): an empty folder and a UNC name lost the name's
  leading backslash, so `\\server\...` counted as a drive path. Fixed: the backslash is dropped only
  after a non-empty folder.

### FTP (T005-T013)

- `CFTPDiskWork::Path` / `Name` are heap-owned (`SetPathName`, `CopyFrom(work, withPathName)`:
  the disk thread copies them in and never back; `LowMem` reported as `ITEMPR_LOWMEM`); `NameCut`
  is gone - nothing is cut; `TooLong` = `FTPDiskWorkTooLong` (units, `SalPathJoinFitsU8`).
- The disk thread's `fullName` / `nameBackup` are `CFTPHeapBuf(FTP_MAX_PATH)`; `DoCreateDir` /
  `DoCreateFile` refuse a join that does not fit (`tooLongName`); the automatic rename counts the
  room in units (`SalPathNameRoomU8`) and shortens at a whole character (`SalNamePrefixBytesU8`).
- `DoListDirectory` / `DoDeleteDir` / `DoDeleteFile` / `DoOpenFileForReading` take the heap
  `fullName`. `CFTPFileToClose::FileName` is heap (exact size). The data connection's
  `TgtDiskFileName` is heap (never NULL: "" or "?" sentinels), its too-long test by units.
- `SolveErrorOnItem`'s `diskPath` / `diskName`, the disk dialogs' `DiskPath` / `DiskName` edit lines
  and transfers (`dialogs7.cpp`), the explore of a local target (`operats6.cpp`) and source
  (`operatsa.cpp`) folder, the upload's link-size buffer (`fs5.cpp`) - all `FTP_MAX_PATH` / heap.
- T013 search, left on purpose: `ctrlcon2.cpp` SaveLog (a log file name the user picks through a
  dialog, not an item path); `fs5.cpp` `nameInCache` (the View disk-cache name - the core's rule of
  260, out of scope, Inbox item of T024); `fs5.cpp` VMS remote-name buffer (a server name, not local).

### Batch Rename (T014-T021)

- `RenNameFitsPath` counts UTF-16 units of the built path against 32,766 less the prefix of its
  start (`SalUtf16UnitsU8Len`, `SalPathExtendedPrefixUnitsU8`); `RenU16Units` removed.
- `LoadSubdir` is a loop over a heap stack of open folders (`CRenWalkState`: find handle and path
  length per level, one shared find data), no depth guard; a folder whose path + `\*.*` does not fit
  `SalPathJoinFitsU8` gets the existing "too long path" box (Skip / Skip all / Cancel) with its whole
  path; ESC, the message pump, `SourceFilesNeedUpdate` and the link rule of 388 as before. A link's
  or file's item is checked by `SalPathFitsU8(..., SAL_PATHFIT_EXTENDED)` (the link check was
  `NameLen < MAX_PATH` bytes).
- `CRegExp::RegExec` calls `_resetstkoflw()` after the `__except` block; `RESubst` returns -1 with
  the expression's error (`CRenamer::GetExecError`) when the state after a search is an error;
  `BuildScript` and the preview show that error instead of "too small buffer".
- Manual mode reads real lines: `CManualLines` (`utils.h/.cpp`) reads the edit's whole text once,
  splits it at CR LF / CR / LF, and serves `Validate` (count, trailing empty lines ignored), the
  caret sync (`GetLineFromChar` of the caret's display-line start), the error cursor
  (`GetLineStart`), `GetManualModeNewName` and the preview (`GetLineU8`). Invalidated on `EN_CHANGE`,
  after `SetWindowTextU8` (a multi-line edit's `WM_SETTEXT` sends no `EN_CHANGE`) and at `Validate`;
  `Load` rereads when the text's length changed. `GetEditLineU8` removed.
- Patterns: `REN_MAX_PATTERN` (= `SAL_MAX_PATH_UTF8`) fields in `CRenamerOptions` (never on a
  stack), `CRenamer::ReplaceWith` duplicated on the heap, the search's pattern buffers
  `CRenHeapText`; `HistoryComboBox` limit `min(textMax - 1, 32,767)` units; transfers with
  `REN_MAX_PATTERN`.
- Registry (contract `contracts/registry-values.md`, standing rule 525): a value that fits the old
  size goes under the old name (the long name deleted), a longer one under `<old> Long` (the old
  name deleted); load reads the old name, then the long one. Options and the three histories.
- `Root` is `REN_MAX_NAME` bytes; `CRenamer` and the preview take it by pointer; the menu and the
  dialog read the panel folder into the heap and check it by units.
- Build fix on the way: `CPreviewWindow::GetItemText` returns `const char*` (it may return `Root`).

### Probe rows redefined (T002)

- deep-guard: 4,100 nested folders (past 282's 1,024 guard and past the 4,000 that overflowed a
  recursion, rule 528) - PASS = listed and renamed at the bottom, no box.
- man-wrap: one real line of 1,032 units for two files - PASS = the "lines must match" box (it was
  any box); 282 read it as two display lines.
- re-deep unchanged (renamed or a box; the END row proves the program alive).
- `quickstart.md` passed `-Expect after`; the FTP probe has no such parameter, the Renamer probe
  takes `fixed` - corrected.

## Measured after (branch 529, Debug x64)

- `saltests`: 663,205 checks, 0 failed (`TestPathJoin529`).
- Encoding guard `--strict` TOTAL 0; `check_path_buffers` 0 findings; `check_plugin_services` 0;
  `check_cp_calls` OK.
- `probe/ren529_probe.ps1 -Expect fixed` -> `probe/result_ren_after.txt`: **PASS 36 / FAIL 0**
  (before 22 / 14). deep-guard renames at the bottom of 4,100 levels; re-deep shows the
  expression's "Stack overflow" box and the program lives; man-wrap refuses "lines must match".
- `probe/ftp529_probe.ps1` -> `probe/result_ftp_after.txt`: **PASS 20 / FAIL 1** (before 5 / 16).
  The FAIL is VIEW (the core's disk cache keeps feature 260's byte rule for plug-ins) - out of
  scope, Inbox item `view-f3-of-an-ftp-file-with-a-long-name-is-refused-by-the` (T024). LISTEN 0
  listening sockets in every block (passive mode). EDGE-OVER END now counts the refused item's
  queue question at exit (1) instead of failing on it.
- An earlier run of the FTP probe (before the empty-folder fix of the shared rule) gave 19 / 2: the
  second FAIL was EDGE-OVER END failing on that expected queue question (probe fix, `End-RowRefused`).

## Regressions (T023), before review 1's fixes

- 199 `ren_83_probe` 6 / 0; 206 `ren_dir83_probe` 10 / 0; 209 `ren_subdir_probe` 8 / 0; 210
  `ren_search_probe` 16 / 0; 254 `ren_regex_probe` 50 / 0 (`probe/result_ren<NNN>_regression.txt`).
- 207 `ren_long_probe` 7 / 1: row long-root expected 207's refusal of a panel folder of 260+ bytes;
  529 works there (renamed in its folder, nothing in C:\ - as 529's own row root-deep). The row's
  expectation is updated to 529's behaviour (`specs/207-renamer-long-source-path/probe/ren_long_probe.ps1`).
- 215 `ftp215_probe` 10 / 2 through `probe/ftp215_passive.ps1` (the maintainer's registry has the
  FTP plug-in's "Passive Mode" 0: the wrapper sets 1 for the run and puts 0 back - "before 0, during
  1, after 0"; PASV in the server log): DL-LONG and UP-LONG expected 215's refusal at 259 bytes; the
  170-letter name now transfers whole, as the item's *Expected* asks. Both rows' expectations are
  updated to 529's behaviour (whole name, content, `RETR` / `STOR <514 bytes>`, no error).

## Second opinions (CLAUDE.local.md)

- agy: at its quota ("Individual quota reached ... Resets in 74h") - no answer.
- codex: answered with an introduction only, no findings. `git status --short` the same before and
  after both calls. Neither counts as a review.

## Review

### Review 1 (independent agent, refute-first) - 1 MUST, 2 SHOULD, 4 NOTE

- MUST M1: the FTP disk thread's automatic rename of an invalid local name called the core's
  `SalMakeValidFileNameComponent`, which cuts at 256 bytes for the plug-in contract - 170 CJK
  letters + `?.txt` became 85 letters without the extension (maintainer decision 1: lengths follow
  Windows). Fixed: `src/common/salvalidname.h` `SalMakeValidNameNoCutU8` (the same changes, never a
  cut; header-only; `TestValidName529` in saltests) used at the four sites of `DoCreateDir` /
  `DoCreateFile`; the room logic in units decides the length. Probe row AUTOREN added (the server's
  LONG + '.', "If Cannot Create File" = automatic rename: the file arrives as LONG).
- SHOULD S1 (215 regression rows read as failures, regressions not recorded): the 215 and 207 rows
  updated to 529's behaviour and all regressions recorded above.
- SHOULD S2 (View (F3) moved out of scope): kept out - the refusal is in the core's disk-cache
  service for every plug-in (feature 260's byte rule, part of the plug-in interface: a plug-in may
  copy the returned path into 260 bytes); changing it is an interface change of its own. Inbox item
  `view-f3-of-an-ftp-file-with-a-long-name-is-refused-by-the` (severity 3). Recorded for the
  maintainer in the closing report.
- NOTE 1 (byte guard with a 32-byte margin refused CJK paths a few units below the limit): the
  margin is gone (`FTPDiskWorkTooLong`); any path Windows accepts fits `FTP_MAX_PATH` bytes and the
  rename keeps within the room in units.
- NOTE 2 (`REN_MAX_PATH_UNITS` unused, comment stale): removed, comments corrected.
- NOTE 3 (`CSourceFile` constructor wrote into an unchecked `malloc`): the constructor leaves an
  item without a name; `LoadSubdir` reports low memory and stops the walk.
- NOTE 4 (`CManualLines` reuses its reading while the length is unchanged): kept - every edit by
  the user sends `EN_CHANGE`, the program's own `WM_SETTEXT` invalidates, and `Validate` rereads
  before a rename; only the preview could show a stale cell for a same-length change without
  `EN_CHANGE`, which the program never makes.

### Review 1 follow-up (found while re-running the probes)

- With "If Cannot Create File" = automatic rename (set by the probe for AUTOREN), EDGE-OVER's END row
  failed: the program did not end. `processor 2016 ms in 2 s` (one core busy); thread stacks taken
  non-invasively with `cdb -pv` (probe option `TC529_HANGSTACKS`): the FTP disk thread in
  `DoCreateFile` -> `SalGetFileAttributes`, in the automatic rename's loop.
- Measured with native calls (Python ctypes, `\\?\` prefix, `C:` = `\Device\HarddiskVolume3`): a
  file path of 32,720..32,746 units is created, 32,747..32,767 refused with error 206 - the real
  limit is 32,767 units of the NT form `\Device\HarddiskVolume3\...`, 16 units below the shared
  rule's 32,762 for `C:\`. Past it, `GetFileAttributesW` answers **0** with error 206 (not
  `INVALID_FILE_ATTRIBUTES`); 32,740 / 32,746 answered 0xFFFFFFFF / error 2.
- So the rename sized the name to the rule's room (61 units), `CreateFileW` refused it (206), the
  attribute check read "it exists", and the numbering " (2)", " (3)", ... never ended.
- Fixed: the FTP rename loops of `DoCreateDir` / `DoCreateFile` never take error 206 of the create
  for a taken name. (A change of the core's `SalGetFileAttributes` - a 0 with an error set read as a
  failure - was made too; review 2 measured it a no-op, the call leaves the last error untouched, and
  it was reverted - see *Review 2*.) EDGE-OVER with the rename: RUN PASS (the
  system's error, no file), END PASS; AUTOREN PASS.
- The rule's 16-unit band and the remaining direct `GetFileAttributesW` checks: Inbox item
  `the-real-long-path-limit-is-lower-than-32-766-units-and` (severity 3, source `measure:529`) -
  changing feature 518's shared rule touches all its callers; nothing is cut or lost (the system
  refuses).
- Regressions re-run after review 1's fixes: 215 through the passive wrapper 12 / 0 ("before 0,
  during 1, after 0"); 207 8 / 0; `ren529_probe` 36 / 0.

### Checks after review 1's fixes

- Build OK; encoding guard `--strict` TOTAL 0; path buffers, plug-in services, cp calls clean.
- `saltests`: 663,223 checks, 0 failed (`TestValidName529` added).
- `ftp529_probe.ps1` -> `probe/result_ftp_after.txt`: **PASS 22 / FAIL 1** (VIEW, out of scope).

### Review 2 (fresh independent agent, refute-first) - 0 MUST, 1 SHOULD, 4 NOTE

All severity 3 or less; by the maintainer's rule (a round with only severity 1-3 findings: no more
fixing, Inbox them and close) the behaviour is not changed further. M1 and the loop fix of review 1
confirmed sound; saltests 663,223 / 0 re-run by the reviewer.

- SHOULD S1: the `SalGetFileAttributes` change was a no-op. Measured by the reviewer (parent of
  32,580 units, counted with the `\\?\` prefix): `GetFileAttributesW` answers 0xFFFFFFFF / error 2
  up to 32,750 units, **0x0 with the last error unchanged** (5 before, 5 after; `GetFileAttributesExW`
  TRUE) for 32,751..32,766, 0xFFFFFFFF / error 3 from 32,767; `CreateFileW` 206 from 32,751. So the
  206 seen in follow-up 1 was the earlier `CreateFileW`'s, and the loop ends only by the FTP loops'
  206 exclusion. Done: the core change reverted (`salfileio.cpp` as on `main`), the record above
  corrected, and the Inbox item `the-real-long-path-limit-is-lower-than-32-766-units-and` rewritten with
  the band and the remaining false question (the first create attempt of `DoCreateFile` /
  `DoCreateDir` asks to overwrite a file that is not there; the overwrite fails with 206, nothing
  lost).
- NOTE 1 (the automatic rename's room includes the 16-unit band): already that Inbox item.
- NOTE 2 (a valid server name over 255 units gets " (2)" without a clash - the first round no longer
  cuts it): Inbox item `ftp-a-server-name-longer-than-255-characters-arrives` (severity 2, review:529).
- NOTE 3 (stale comment of the removed `RenU16Units` in `crenamer.cpp`): the line removed (comment
  only).
- NOTE 4 (an older build reading the Renamer histories stops at the first entry stored only under
  `... Long N`): the trade-off of standing rule 525's contract (`contracts/registry-values.md`) -
  only history entries, kept.

### Checks after review 2

- Build OK; `saltests` 663,223 checks, 0 failed.
- `ftp529_probe.ps1` (automatic rename on, the core change reverted) -> `probe/result_ftp_after.txt`:
  **PASS 22 / FAIL 1** (VIEW, out of scope); EDGE-OVER RUN / END and AUTOREN PASS - the loop ends by
  the FTP exclusion alone. Registry restored and identical.
