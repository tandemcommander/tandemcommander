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
