# Fix log - 524 byte limits kept

Backlog item `259-byte-limits-kept` (merged with `compare-directories-refuses-paths-over-259-bytes`,
`archive-update-copy-selected-to-refuses-long-targets`,
`user-menu-list-commands-refused-when-the-first-selected-item`,
`rescue-path-goes-to-the-windows-drive-root-when-documents`,
`the-archiver-auto-configuration-folder-list-shows-a-259-byte`). One feature, never split (maintainer
decision 2026-12-20). The batch's stop limits count ten attempts / ten reviews (CLAUDE.local.md and the
item's decision; the decision itself is procedure, spec *Clarifications*).

## Measured at 66a4223ab (step 3, by reading)

Every site located with Grep at HEAD (see spec *Background*):

- `src/pack1.cpp` / `src/pack2.cpp`: `PackArchiveNameFitsHandler(..., SAL_ARCHIVE_HANDLER_EXTERNAL)` refuses
  an archive name of `MAX_PATH` bytes or more; `currentDir`, `tmpDirNameBuf`, `tmpListNameBuf`,
  `rootPath` are `char[MAX_PATH]`; `cmdLine[PACK_CMDLINE_MAXLEN]` = 1,040 bytes.
- `src/tasklist.h` `CCommandLineParams`: 3 x `char[2 * MAX_PATH]`; `src/salamdr1.cpp`
  `GetCommandLineParamExpandEnvVars` refuses 520+ bytes; `-c` cut by `lstrcpyn(ConfigurationName, ..., MAX_PATH)`.
- Hot paths: `SetUnescapedHotPath` refuses `2 * MAX_PATH` bytes; `HOTPATHITEM_MAXPATH` (1,040) buffers.
- `src/mainwnd5.cpp`: `char path[MAX_PATH]`, `newLeftSubDir[MAX_PATH]`, `leftFilePath[MAX_PATH]` ->
  `IDS_TOOLONGNAME` + `canceled`.
- `src/salamdr3.cpp` `CFileTimeStamps::CopyFilesTo`: `SalU8ToW(name) > MAX_PATH` -> refused.
- `src/mainwnd4.cpp` `UserMenu`: `strlen(path) >= MAX_PATH || strlen(name) >= MAX_PATH` -> refused.
- `src/salamdr6.cpp` `GetIfPathIsInaccessibleGoTo`: `GetMyDocumentsOrDesktopPath(path, MAX_PATH)`.
- `src/packac.cpp`: `strncpy_s(Buffer, BufferLen = MAX_PATH - 1, path, _TRUNCATE)` (258 bytes, cut).

## Research measurements (Windows 11 26300, LongPathsEnabled = 1)

`specs/524-byte-limits-kept/probe/m524.cpp`, built with (from a `vcvars64` prompt, in `%TEMP%\m524bin`):

```text
cl /nologo /EHsc /O1 /utf-8 specs\524-byte-limits-kept\probe\m524.cpp /Fe:m524.exe
cl /nologo /EHsc /O1 /utf-8 specs\524-byte-limits-kept\probe\m524.cpp /Fe:m524_lpa.exe /link /MANIFEST:EMBED /MANIFESTINPUT:specs\524-byte-limits-kept\probe\lpa.manifest
```

Results in `research.md` R1 (current folder of a started program: folder + `\` <= 259 units, 258 without
the backslash; `ERROR_DIRECTORY` beyond, long-path awareness changes nothing), R2 (7-Zip 22.01: archive,
target, list file to 5,000 units; only the working folder limited), R3 (`ExtractIconExW` 259 units),
R9 (a program's own path 259 units).

## Work log

### T002 - the probe before (2026-12-22)

`probe/pr524_probe.ps1` on the hidden desktop against the build of `main` 66a4223ab (saved in
`%TEMP%/tc524_main`), `tools/run_on_hidden_desktop.ps1`; `probe/result_before.txt` (three runs merged:
the start-message handling and the Drives... route of the list rows were added between them).
Every defect of the item reproduced:

| Row | Before |
|---|---|
| CMP-A300 / CMP-C300 / CMP-E600 | "Cannot finish operation because of too long name", nothing marked (ASCII 300 too: the buffers are `MAX_PATH` bytes) |
| CMDL-C600 / CMDL-E600 | "The path specified is too long." before the main window, the panel opens elsewhere |
| HAND-SHORT | PASS (control) |
| HAND-C600 | the second start shows "The path specified is too long." and stays; the first copy keeps its folder |
| HOT-C600 | Go to hot path 1 does nothing (the 1,698-byte path refused at the registry load) |
| ARC-LIST | a `.arj` (7-Zip console, external) in a 306-unit / 816-byte folder: `-l` into it does not open it |
| UM-LISTFIRST | "Cannot finish operation because of too long name" (first item 305 units / 817 bytes) |
| UM-INITDIR | an initial folder of 230 units / 602 bytes: the command runs in the panel's folder |
| RESCUE-SHORT | PASS (control) |
| RESCUE-LONG | Documents of 240 units / 640 bytes: the rescue goes to `C:\` |
| ELB-ARC-259B | a search folder of 259 bytes is stored as 258 (cut by `strncpy_s(..., _TRUNCATE)`) |
| ELB-ARC-CJK259 | 259 CJK letters (777 bytes): "The path specified is too long." |
| ELB-UM-CJK259 | a User Menu item name of 259 CJK letters: "The text is too long." |

Every END row PASS (no crash, no report); registry restored identical every run.

### T003-T005 - foundation

- `src/common/salpathfits.h`: targets `SAL_PATHFIT_WORKDIR` (folder + its backslash <= 259 units, R1) and
  `SAL_PATHFIT_CMDLINE` (<= 32,766 units, R4).
- `src/common/sallonglimits.h` (new, header-only): `SalExternalArchiverTakesLongPaths` /
  `SalExternalArchiveNameFits` (7-Zip extended, others 259 units), `SalWorkingDirChoice`,
  `SalCmdLinePathFitsOlderCopy` (519 bytes), `SalLongPathsBlockBuild/Size/Parse` (hand-over content).
- `SalFitWorkingDirU8` (`src/salamdr3.cpp`, `src/consts.h`): the folder, else its short form through
  `GetShortPathNameW` of the extended form, else FALSE.
- `src/saltests/ll524_tests.inc` `TestLongLimits524`. Build: BUILD SUCCEEDED; saltests 662,408 checks, 0 failed.

### T006-T008 - US1 Compare Directories (`src/mainwnd5.cpp`)

- Every path buffer of the reader, the recursion, the by-content comparison and the progress texts is a
  `CSalPathBuf` (heap; `CmpDirsAppend` keeps `SalPathAppend`'s rules - nothing for an empty name, no
  backslash after an empty base, needed for archive paths); the start-up progress texts read into a
  `CSalMaxPathBuffer`. "Too long" only when a full disk path does not fit `SAL_PATHFIT_EXTENDED`.
- An unreadable folder or file (`IDS_CANNOTREADDIR`, `IDS_ERROR_OPENING_FILE`, `IDS_ERROR_READING_FILE`):
  `CmpDirsAskSkipOrCancel` - a heap message (the path whole, was cut by `_snprintf_s(_TRUNCATE)` in a
  `2 * MAX_PATH + 200` buffer) with the buttons *Skip* (existing `IDS_MSGBOXBTN_SKIP` as an alias of OK)
  and Cancel. Skip keeps the old OK meaning: the pair counts as different, the rest is compared. The
  error at the end of an enumeration had only OK (could not cancel); it asks the same now.
- Probe (new build): CMP-A300, CMP-C300, CMP-E600 PASS (before FAIL "too long name"); new row CMP-SKIP
  (L\A denied listing by icacls) PASS: asked with Skip, B marked, the comparison completed.

### T009-T013 - US2 `-L/-R/-A`, the hand-over, `-c`

- `src/tasklist.h`: `CProcessListItem::Reserved1` -> `Capabilities` (= `TL_CAPS_LONG_CMDLINE_PATHS` in every
  524 copy); `CCommandLineParams` + `LongPathsPID/Size/Mapping` (16 bytes at the end, `CProcessList` 29,876 ->
  29,892 bytes); `TL_PROCESSLIST_SIZE_BEFORE_524`; `CCommandLinePanelPaths` (heap paths, in-process only);
  `CmdLinePanelPath(field, whole)`.
- `src/tasklist.cpp`: the view must hold the pre-524 size; `LongFieldsUsable` when it holds the new one too
  (copies and writes of the new fields only then). Requester (`ActivateRunningInstance`): a path over 519
  bytes goes into an unnamed mapping (`SalLongPathsBlockBuild`), `Version = 2`; a receiver without the
  capability is not asked (`*refused`). Receiver (control thread): `ReceiveLongCmdLinePaths` duplicates the
  mapping from the requester (`PROCESS_DUP_HANDLE`), maps it read-only, copies it to private memory, parses
  it (`SalLongPathsBlockParse`), all before "processed"; any failure drops the paths (the fixed fields of a
  long path are empty: that panel is not changed - never a cut path).
- `src/salamdr2.cpp` `CheckOnlyOneInstance`: a refused hand-over shows `IDS_TOOLONGPATH` and ends the start.
- `src/salamdr1.cpp`: the arguments buffer is as long as the command line (was 4,096 bytes); every -L/-R/-A
  value is expanded into a `CSalMaxPathBuffer`, refused when a disk path does not fit `SAL_PATHFIT_EXTENDED`,
  kept whole (`SetCmdLinePanelPath`) and in the fixed field only when it fits 519 bytes; the main loop takes
  the received paths with the parameters (`Swap` under `CommandLineParamsCS`). `LoadConfig` (start-up,
  `src/mainwnd2.cpp`) and `ApplyCommandLineParams` (`src/mainwnd3.cpp`) use the whole paths.
- `-c` (finding on the way, severity 3): `ConfigurationName` is `3 * MAX_PATH` bytes; a full `-c` name over
  259 units (or the buffer) is refused with `IDS_TOOLONGPATH` and the start ends with that one message (was
  cut to 259 bytes and the cut name used); a relative name that does not fit stays unused as before.
  `CM_SAVECONFIG`'s folder buffer grew with it (`char path[sizeof(ConfigurationName)]` - it copied up to
  the last backslash of ConfigurationName into `MAX_PATH`).
- Probe (new build, `-OldExe` = the build of `main`): CMDL-C600, CMDL-E600 PASS (before FAIL); HAND-SHORT,
  HAND-C600 PASS (before FAIL); HAND-OLDRECV-C600 PASS (an older running copy is not asked: "too long", its
  panel unchanged); HAND-OLDRECV-SHORT, HAND-OLDREQ-SHORT PASS (short paths both ways between versions);
  CFGC-A300 PASS (before FAIL: the cut name was used, "file not found", the program started).
