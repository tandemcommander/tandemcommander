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

### T014-T016 - US3 hot paths

- `src/mainwnd.h`: `HOTPATHITEM_MAXPATH` = `2 * SAL_MAX_PATH_UTF8` (any path Windows opens, every `$` doubled
  when stored; was `4 * MAX_PATH` bytes) - never a stack buffer of that size; `GetDisplayNameAlloc`.
- `src/mainwnd1.cpp`: `Load` reads Name and Path whole (`ReadHotPathValue`: `GetSize` + heap; a value over
  the old 1,040 / 260-byte buffers used to fail with a "more data" message and leave the slot empty, and the
  next save then wrote the empty slot - the hot path was lost); the pre-47 `$` doubling on the heap; `Save`
  writes the label whole; `SetUnescapedHotPath` refuses only what does not fit `SAL_MAX_PATH_UTF8` (was
  `2 * MAX_PATH` bytes: a folder of 174 CJK letters) and escapes on the heap; `HotPathSetBufferPath` is a
  `CSalHeapString`; `GetExpandedHotPath` takes a `SAL_MAX_PATH_UTF8` buffer.
- Callers with `CSalMaxPathBuffer`: `src/fileswn1.cpp` (`GotoHotPath`, `SetUnescapedHotPath`,
  `SetUnescapedHotPathToEmptyPos`), `src/drivelst.cpp` (context menu of a hot path in the drive list),
  `src/salamdr3.cpp` (`InvokeDirectoryMenuCommand`: hot path and panel location into a dialog field - the
  field's own size still decides, refused when it does not fit). `-AJ` (jump list) already expands into the
  US2 `CSalMaxPathBuffer`.
- `src/dialogs4.cpp` (hot path page `Validate`: the path on the heap), `src/jumplist.cpp` (arguments on the
  heap, the `SetArguments` limit counted in UTF-16 units: an entry that does not fit is left out, never
  cut), `src/cfgimport.cpp` (`CfgImpSameHotPath` and the current path on the heap - two stack arrays of
  `HOTPATHITEM_MAXPATH` would now be 393 KB), `src/toolbar7.cpp` (a hot path button's tooltip is cut at a
  whole letter; finding on the way, severity 2: `lstrcpyn` could end it in half a letter).
- Labels (menus, list of the page, jump-list title) stay `MAX_PATH` bytes for display, cut at a whole letter
  (`GetDisplayName`, feature 047) - text shown, not a path used.
- Probe: HOT-C600 PASS (before FAIL: the panel stayed in the start folder); new row HOT-SAVE-C600 (a long hot
  path without a name: Save configuration, then a second start goes to it) PASS 3/3 on the new build, FAIL
  SAVE + RUN on `main` (the stored path came back empty - the configured hot path was lost on the first
  save). Assigning a hot path with Ctrl+Shift+digit needs real keyboard state: NOT DRIVEN (release
  checklist).

### T017-T019 - US4 external archivers

- `src/common/sallonglimits.h`: `SalExternalArchiverUidOfCommand` (a command starting with
  `$(SevenZipExecutable)` / `$(Rar32bitExecutable)` - the program's own tables, the default entries and
  Archivers Autoconfiguration write these - else 0, classic) and `SalWorkingDirAncestorLen` (the deepest
  folder at or above a long one that fits `SAL_PATHFIT_WORKDIR`, cut at a backslash, never above the root
  `X:\` / `\\server\share\`); saltests +30 checks (662,438, 0 failed).
- `src/salamdr3.cpp` `SalFitWorkingDirU8(..., allowAncestor)`: the folder, its short form, and only with
  `allowAncestor` the deepest folder above - used for the program's own 7-Zip commands (every path on them
  absolute: list, extract, extract one). A user's custom unpacker, RAR's pack and delete (names relative
  to the working folder) never run elsewhere: the folder or its short form, else "too long".
  `RemoveTemporaryDir` walks a folder of MAX_PATH bytes or more too (the walk is on the heap since 260):
  an archiver's temporary folder in a long target was left behind with its files.
- `src/pack3.cpp`, `src/pack.h`: `PACK_CMDLINE_MAXLEN` = `SAL_MAX_PATH_UTF8` (any command line Windows
  takes) and `PackCmdLineFits` (32,766 units, `IDS_PACKERR_CMDLNLEN`); `SPackExpData::Buffer` on the heap;
  `PackExpArcDosName` refuses a substitute DOS name for an archive of MAX_PATH bytes or more (it copied
  the name into `char[MAX_PATH + 50]`; reachable now that RAR takes 259 units of CJK); `PackExpExeName`
  holds a program path of 259 units of any characters (`PACK_PROGRAM_PATH_BYTES` = 3 * MAX_PATH; it cut
  the path at 257 bytes) and refuses a longer one; `PackRunArchiver`, `PackGetProgramName`,
  `PackReportExitCode` keep the command line on the heap. New `PackExternalArchiveNameFits` (7-Zip:
  Windows' limit; RAR and unknown: 259 units), `PackArchiveNameFitsUnpacker` (used by the entry checks of
  `src/fileswn2.cpp` and `src/fileswn3.cpp`, which refused a 7-Zip archive of 260+ bytes before listing),
  `PackUnpackerTakesLongTarget`, `PackFitWorkingDir`; `PackArchiveNameFitsHandler(EXTERNAL)` = the classic
  units rule; `src/fileswna.cpp` (pack into an existing archive) asks by the archiver's UID.
- `src/pack1.cpp` (list, unpack, extract one): the temporary folder beside the target in
  `SAL_MAX_PATH_UTF8` (`PackMakeExtractTmpDir`: an archiver that does not take long paths gets it only when
  it fits 259 units), command line and working folder on the heap; `PackUniversalUncompress` got
  `ownCommand` (TRUE only from `PackUncompress`, the program's own table). `src/pack2.cpp` (pack, delete):
  the name rule by UID, the source folder decided as the working folder (folder or short form) instead of
  `PackPathFitsMaxPath` (259 bytes), command line and buffers on the heap.
- `src/fileswn7.cpp` `UnpackZIPArchive` (Copy from an archive): the target, the folders it creates and
  the messages on the heap (the dialog held MAX_PATH bytes: "The path specified is too long." for a target
  of 300 CJK letters); a target of MAX_PATH bytes or more is taken only for an external archiver - a
  plug-in keeps the target limit its interface always had (its own buffers were never measured for
  more; recorded, not changed).
- Program paths of the archivers and the commands / arguments of custom (un)packers: the loaders
  (`CArchiverConfig::Load`, `CPackerConfig::Load`, `CUnpackerConfig::Load`) read `PACK_CFG_VALUE_BYTES`
  (MAX_PATH + 1 units of any characters; were MAX_PATH + 2 bytes - a program in a folder of CJK letters was
  not read back), and `src/dialogsp.cpp` checks those fields by units (`PackerCmdValueFits`); extensions
  and titles keep their byte limit (not paths).
- Probe: ARC-LIST PASS (before FAIL "too long"), ARC-EXTRACT PASS (target 300 CJK units: both files
  extracted; before FAIL). RAR is not installed: its 259-unit rule is covered by saltests only (T033 Inbox
  item asks a person to measure Rar.exe).

### T020-T022 - US5 User Menu

- Measured first (`cmd.exe` 10.0.26300, LongPathsEnabled = 1): `cd /d` enters a folder of 344 units, but
  any program started there fails with "The current directory is invalid" - a batch file's "cd" line must
  enter the folder as Windows takes a current folder (R1), the same rule as a started program's.
- `src/mainwnd4.cpp`: `GetNextFileFromPanel` lost feature 225's 259-byte check of the panel path;
  `UserMenu` lost the 259-byte refusal of every item's folder and name (feature 280's
  `strlen(path) >= MAX_PATH || strlen(name) >= MAX_PATH`) - the reproduction of the merged item
  `user-menu-list-commands-refused-when-the-first-selected-item`. `ExpandCommand2` holds the full name,
  its short form and the expanded arguments on the heap (were MAX_PATH / 32,772 bytes) and refuses a
  full name only beyond `SAL_PATHFIT_EXTENDED`. The arguments, the initial folder, the batch file's "cd"
  folder and the items' folders are heap buffers. The folder a command runs in (Initial Directory, else
  the item's folder) goes through `SalFitWorkingDirU8` (no ancestor): the folder, else its short (8.3)
  form, else "too long name" and nothing runs (direct route: `lpDirectory`; batch route: the "cd" lines
  and the batch file's own current folder). A batch Initial Directory that fits keeps its own "cd" text
  (cmd expands its `%VAR%`); one that does not enters its short form.
- `src/usermenu.h`: `USRMNUARGS_MAXLEN` = `SAL_MAX_PATH_UTF8`, `USRMNUARGS_MAXUNITS` = 32,766 units (the
  command line), with a `static_assert`; `CUserMenuIconData::FileName` on the heap (`strcpy_s` into
  `char[MAX_PATH]` ended the program for a longer one - reachable now that the icon is loaded whole).
- `src/execute.h` `CUserMenuAdvancedData`: the lists, `$(FullPathLeft/Right)` and the compared names in one
  heap block (`IsGood()`; were 2 x 32,772 + 4 x 260 bytes on the stack - `$(FullPathLeft)` of a panel of 87
  CJK letters was "too long name"); `src/mainwnd3.cpp` and `src/finddlg1.cpp` check it and fill
  `UM_ADV_PATH_SIZE`; the compare-names dialog (`src/dialogs2.cpp`) takes 32,766 units.
  `src/execute.cpp` `ValidateUserMenuArguments`: its scratch buffer on the heap.
- `src/mainwnd2.cpp` (load): arguments, initial folder and icon read into `SAL_MAX_PATH_UTF8`; a longer
  stored value was replaced by the default and saved over the stored one at exit (measured on main:
  UM-KEEP-SAVE lost all three silently). `src/cfgimport.cpp`: the settings import takes the same.
- `src/dialogs4.cpp` (User Menu page): arguments and initial folder by units (`SalUMItemTextFits`, fields
  limited to 32,766 units; were 32,772 / 260 bytes); Change icon: the icon file on the heap (its
  `strncpy` into `char[MAX_PATH + 10]` overran for a stored value that is now loaded whole).
  `src/dialogs3.cpp` `CChangeIconDialog`: an `iconFileSize` (default MAX_PATH), the name read whole,
  the messages through `CSalHeapString` (two `sprintf` into 1,024 bytes). `src/salamdr3.cpp`:
  `SalClassicPathWAlloc` (the path or its short form when it fits 259 units, R3) for `ExtractIconExW`
  (the dialog and `ExtractOneIconU8`); `CUserMenuItem::GetIconHandle` holds the file whole.
- `src/common/salshell.h`: the command shell's Custom arguments (`SAL_SHELL_ARGS_MAX`, "parity with the
  User Menu") follow: `SAL_MAX_PATH_UTF8`, field limited to 32,766 units (`src/dialogs4.cpp`).
- Probe (`-Only UM`, hidden desktop), new build 14 PASS / 0 FAIL; main (`%TEMP%/tc524_main`) 7 FAIL:
  UM-LISTFIRST (main: "too long name"), UM-INITDIR (main: ran in the start folder), UM-INITDIR-SHORT0/1
  (300 CJK units: new runs in `...\838C~1\B626~1`, a marker file seen there; main: start folder),
  UM-INITDIR-NOFIT (300 units of 8-letter components: new "too long name", nothing runs; main ran the
  command in the start folder - another folder), UM-ARGS-CJK (12,000 CJK letters through Windows
  PowerShell - cmd.exe takes only 8,191 - output equal; main: no output, the arguments were lost and an
  interactive program was started - the probe ends such a child), UM-KEEP-SAVE (main: arguments, initial
  folder and icon lost at Save). Registry restored identical both times.

### T023-T024 - US6 Archive Update > Copy Selected To

- `src/salamdr3.cpp` `CFileTimeStamps::CopyFilesTo`: the target folder is held whole
  (`CSalMaxPathBuffer`, was `char[MAX_PATH]`); every item whose source or target fits 259 units goes to
  the shell's copy as before, the others are copied by the program one by one after it
  (`CopyEditedFileLongU8`: missing folders after the root created, an existing directory refused, an
  existing file replaced only after the user's Yes - No keeps it - a failure reported with the path and
  Windows' text). Before, one such item made the whole copy "too long name" and nothing was copied.
- `src/shellib.h/.cpp` `GetTargetDirectory`: a `pathSize` parameter (default `MAX_PATH`, at most
  `SAL_MAX_PATH_UTF8`); Copy Selected To passes its whole buffer. The other callers keep `MAX_PATH`
  (a folder longer than that is refused there with `IDS_TOOLONGPATH`, never cut) - leftover item.
  A folder shortcut's target is still read into `MAX_PATH` bytes (refused when longer; unchanged).
  Debug-only probe seam `TC_PROBE_PICKFOLDER_FILE` (the file's UTF-8 text is the picked folder; the
  picker cannot be driven on the hidden desktop), like `TC_PROBE_MYDOCS_FILE`.
- `src/dialogs5.cpp`: the picker starts in the archive's folder at any length (it was dropped when the
  folder had `MAX_PATH` bytes or more).
- No pure rule came out of this (the decision is `SalPathFitsU8`, already in saltests): no new checks.
- Probe `-Only ARC-COPYSELTO` (hidden desktop). New build: 10 PASS / 0 FAIL - SHORT (control, shell
  route), A250 (250 ASCII units + `\sub\e.txt` = 260 units), C300 (300 CJK units / 810 bytes), EXIST
  (an existing file: the question shown, Yes replaces), KEEP (No keeps the old file). Negative control:
  main 66a4223ab plus only the seam (worktree `%TEMP%/tc524_negs`, own build folder): 3 FAIL - A250
  "Cannot finish operation because of too long name.", C300 and EXIST "The path specified is too long."
  (the picker's MAX_PATH bytes), nothing copied, the old file kept; SHORT PASS on both. Registry restored
  identical both times.
- Trap met: the probe's Windows PowerShell started from PowerShell 7 had no `Get-FileHash` (the
  parent's PSModulePath) - the registry was restored but the check failed; the probe now has a .NET
  fallback (hashes compared by hand that time: identical). A program the probe ends leaves its
  `SAL*.tmp` cache folder, and the next start asks whether to delete it; the probe answers No and
  removes the folders made during its own run at the end.
- Owed to a person (release checklist): Copy Selected To with the real folder picker into a folder
  longer than 259 units.

### T025-T027 - US7 the rescue path ("If the path is inaccessible, go to")

- `src/cfgdlg.h`: `Configuration.IfPathIsInaccessibleGoTo` is `SAL_MAX_PATH_UTF8` bytes (was MAX_PATH).
  R7 said a heap string; a member array of the one global `Configuration` has the same effect (the
  structure is never copied - `CommandShellProgram[SAL_MAX_PATH_UTF8]` is the precedent) with less code.
- `src/salamdr6.cpp` / `src/consts.h`: `GetIfPathIsInaccessibleGoTo(path, pathSize, forceIsMyDocs)`;
  Documents or the configured path whole; one that does not fit `pathSize` gives the Windows drive root
  (feature 386's rule), never a cut path. Every caller passes its size; the one call with `TRUE` as its
  second argument (the settings page) was changed by hand (it would have compiled as a size of 1).
- `src/fileswn2.cpp`: both rescue routes hold the path whole (`CSalMaxPathBuffer`); the "path shortened"
  message is built on the heap (2 x MAX_PATH + 100 bytes cut it).
- `src/dialogs5.cpp` (Configuration > Drives): the field shows the path whole and takes 32,766 units;
  Browse starts from and returns a folder of any length (`GetTargetDirectory` with the buffer's size).
- `src/mainwnd2.cpp`: the stored value is loaded whole (a longer one was read as empty and saved over the
  stored one); `src/bugreprt.cpp`: the bug report writes the path on its own line (was `sprintf` into
  1,024 bytes - an overrun now that the value can be longer).
- `src/zip.cpp` `SALCFG_IFPATHISINACCESSIBLEGOTO`: the plug-in interface stays MAX_PATH bytes; a longer
  rescue path gives the Windows drive root there (R7; nothing cut).
- Probe `-Only RESCUE` (hidden desktop): new build 10 PASS / 0 FAIL; main (with the seam) 5 FAIL:
  RESCUE-LONG (Documents of 240 units / 640 bytes: main `C:\`), RESCUE-CFG300 (a configured 300-unit path:
  main `C:\`), RESCUE-CFG300-SAVE (main stored an empty value - the user's path lost), RESCUE-PAGE-SHOWN
  (main: an empty field), RESCUE-PAGE-TYPED (400 units typed: main refused, nothing stored). Registry
  restored identical every time.

### T028-T030 - US8 the shared in-place list edit (`CEditListBox`) and the archivers' auto-configuration

- `src/edtlbwnd.h/.cpp`: the edit takes `EDTLB_MAX_UNITS` = MAX_PATH - 1 UTF-16 units (was MAX_PATH);
  the buffer handed to the owner is `EDTLB_BUFFER_SIZE` = 3 x MAX_PATH bytes (was MAX_PATH): 259 CJK
  letters (777 bytes) pass whole (R6). The 468 refusal (a text over the buffer) stays for text put in
  without typing.
- Owners audited (what each stores, what each shows):
  - User Menu names (`dialogs4.cpp`), Find ignore paths (`finddlg2.cpp`), packer / unpacker titles and
    extension lists (`dialogsp.cpp`), auto-configuration folders (`packac.cpp`): heap - nothing cut.
  - Highlight / viewer / editor masks (`dialogs4.cpp`, `dialogs5.cpp`): `MAX_GROUPMASK` = 1,001 bytes -
    holds 779 bytes.
  - Find option names (`find.h` `ITEMNAME_TEXT_LEN`): was 2 x MAX_PATH + 10 = 530 bytes - a 259-letter
    CJK name would have been stored cut by `lstrcpyn`; now 3 x MAX_PATH + 10 (an internal structure,
    loaded from the registry with the same constant).
  - Display (`edtlbGetData`): every owner copies with `SalElbDisplayCopyU8(Buffer, BufferLen + 1, ...)`
    and sets `Cut` when the stored text is longer (469's rule): the masks were `lstrcpyn` at MAX_PATH
    bytes (cut mid-letter, and the cut text went back on Enter), the packers' lists `strcpy` (overran the
    buffer for a long title from the registry), the auto-configuration folders `strncpy_s(_TRUNCATE)`
    (measured on main: ELB-ARC-259B - a folder of 259 bytes shown and stored back as 118 units - the
    item's own finding), Find passed MAX_PATH instead of the buffer's size.
- `src/packac.cpp` the disk search: a program is considered when its whole path fits MAX_PATH - 1 units
  (R9: what Windows starts) and a folder is searched while it fits - both were `< MAX_PATH` bytes, so a
  folder of 100 CJK letters was never searched. `ConsiderKnownFile` / `ProbeKnownLocations` hold the
  UTF-8 form of 259 units (were MAX_PATH bytes: a 7-Zip folder of more than 259 bytes was skipped, and
  the folder of a known file was cut at MAX_PATH bytes). Not driven by the probe (the found list is
  another process's list view): a release-checklist line.
- Probe `-Only ELB` (and `UM-KEEP`): new build 8 PASS / 0 FAIL; main (with the seam) 3 FAIL:
  ELB-ARC-259B (shown 118 units, stored cut), ELB-ARC-CJK259 ("The path specified is too long."),
  ELB-UM-CJK259 ("The text is too long."). ELB-UM-SHORT (control) PASS on both.
- Findings on the way (probe, severity 2): ELB-UM-CJK259 had never been able to pass - the seeded item
  had an empty initial folder, refused at OK ("Empty string is not allowed here.") and the probe then
  closed the dialog; and UM-KEEP-SAVE passed even when nothing was saved (an unsaved menu "keeps" its
  texts). The seed has a folder now, a control row ELB-UM-SHORT proves the route, and UM-KEEP-SAVE
  checks that the save wrote a value it had removed.

### T031-T033 - checks

- `python tools/check_encoding.py --strict`: TOTAL 0; `python tools/check_cp_calls.py`: OK.
- `build.cmd` (Debug x64): BUILD SUCCEEDED; no UI string, menu or dialog resource changed (T032: no
  translation refresh needed - `git diff main -- src/lang translations` is empty).
- saltests: 662,438 checks, 0 failed.
- The whole probe on the new build (`-OldExe` = main 66a4223ab with the picker seam, for the mixed-version
  hand-over rows), hidden desktop: `probe/result_after.txt` - 74 PASS / 0 FAIL / 0 NOT DRIVEN, nothing left
  running, fixture removed, registry restored identical. Every row that failed before (T002 and each
  part's negative control) passes.
- T033: Inbox items `measure-rar-console-at-259-260-units` (RAR's rule measured by a person-installed
  Rar.exe) and `folder-picker-other-dialogs-refuses-over-259-bytes` (the picker's other callers keep
  MAX_PATH bytes; the plug-in route is interface) - both `leftover:524`.

## Review

### Round 1 (independent agent, refute-first, 2026-12-22)

- **M1 MUST** - `-c` accepted only CLASSIC (259 units) while the import opens the file through `\\?\`:
  a configuration file in a deeper folder was refused although Windows opens it. Fixed:
  `ConfigurationName` is `SAL_MAX_PATH_UTF8` bytes and `SetConfigurationNameWhole` checks
  `SAL_PATHFIT_EXTENDED`; `config.reg` beside the program is checked the same way. A relative `-c`
  whose program-relative form does not fit and that `%APPDATA%` does not have is refused with
  `IDS_TOOLONGPATH` at the start (it was silently ignored). Probe CFGC-A300 (a 301-unit `-c` file):
  main FAIL ("cannot find the file" - the name was cut), new PASS (the import names `config.reg`).
- **M2 MUST** - Copy Selected To (US6) overwrote an existing file in place: a copy failing midway lost
  the old file. Fixed in `CopyEditedFileLongU8` (`src/salamdr3.cpp`): the existing target is checked
  first (a folder is refused; a file asks `IDS_FILEALREADYEXIST`, and No returns before any folder is
  created); a replacement is written to a temporary file beside the target (`SalCreateTempNextToW`) and
  put in place by `SalReplaceWithTempW` (feature 105); a kept or left-aside state is reported with the
  temporary file's name. Probe ARC-COPYSELTO-EXIST / -KEEP now also check that nothing else is left
  beside the target. A copy failing midway (disk full) is not drivable on the hidden desktop: a release
  checklist line.
- **S1 SHOULD** - the program path for a relative `-c` was read into MAX_PATH bytes. Fixed
  (`sizeof(ConfigurationName)`). The `%APPDATA%` helper keeps MAX_PATH: `SHGetFolderPathW` itself is
  limited to MAX_PATH, and a profile folder is `C:\Users\<name of at most 20 letters>`.
- **S2 SHOULD** - a hand-over whose long paths could not be read from shared memory was acknowledged
  and dropped silently. Fixed (`src/tasklist.cpp`): the request is not taken and not acknowledged; the
  requester times out and opens its own window with the paths whole.
- NOTEs checked and accepted: the shared memory of the hand-over is sound; the 7-Zip ancestor folder
  is safe; `pack2` `dstNameBuf` is safe; the ANSI/OEM list file keeps its byte limit (the list format
  is the archiver's); an older build reading a long value loses it on downgrade (not new in kind - the
  same as every value written whole since 097).

### Second opinion (codex, read-only, input only - not a review round)

`git status --short` was the same before and after. Each claim was checked in the code:

| # | Claim | Verdict | Done |
|---|---|---|---|
| 1 | Copy Selected To: target checked, then overwritten (race) | real | the new file is copied with fail-if-exists; replacement through a temporary file |
| 2 | external unpacker: a relative target expanded past the plug-in's MAX_PATH | real | `ParsePath` gets MAX_PATH for a plug-in unpacker, the long size only for an external one |
| 3 | `PackExpArcDosName` `strcpy` of a long path into `DOSTmpFile[MAX_PATH]` | real | refused (`return NULL`) when the path does not fit |
| 4 | hot path import: the name limited to MAX_PATH, a long path line cut | real | both limits `HOTPATHITEM_MAXPATH`; a too-long line in Replace mode keeps the slot; `curName` read whole |
| 5 | hand-over failure acknowledged | real (= S2) | fixed |
| 6 | `SalGetTempFileName` heap branch for a long folder | real | the heap branch is taken for a long folder when the caller's buffer is larger than MAX_PATH; the list-file part is not real (`%TEMP%` is a MAX_PATH folder) |
| 7 | Pack / Unpack dialogs refuse a long target for an external archiver | real | `CPackDialog` / `CUnpackDialog` take the buffer size and allow it for an external archiver (`TargetLimit()`); plug-ins keep MAX_PATH (interface) |
| 8 | relative `-c` silently ignored | real | refused at the start (M1) |
| 9 | Copy Selected To goes on after a cancelled shell copy | real | the long-copy loop stops when `fAnyOperationsAborted` |
| 10 | `ReadHotPathValue` treats low memory as a missing value | pre-existing, low memory only | note |
| 11 | folder picker callers take MAX_PATH | real for the core | the core callers (Ctrl+B / directory menu, User Menu browse, Find Look in, Change Drive Network, `BrowseDirCommand`) use heap buffers; the plug-in route stays (interface) - Inbox |
| 12 | rescue path: a bare `C:` needs one more byte | real | the need counts the added backslash |
| 13 | Documents provider `WCHAR[MAX_PATH]` | not reachable | the shell's Documents folder cannot be longer than 259 units |
| 14 | `GetExpandedHotPath` result unchecked | not a defect | every caller checks the expanded path before use |

The remaining NOTEs (a progress line cut at 519 bytes in `dialogs6.cpp`, a diagnostic program name cut
in `PackGetProgramName`) are display-only, severity 1-2.

## Findings fixed on the way (review round 1 and its second opinion)

- Pack (`src/fileswn7.cpp` `Pack`, `src/dialogs3.cpp` `CPackDialog`): with an external packer the
  archive name may be as long as Windows takes; the overwrite-aside folder is built whole (was
  `lstrcpyn` at MAX_PATH - a cut folder name). Probe PACK-DLG-C300 (7-Zip, `p.7z` in a 300-letter CJK
  folder, checked with `7z l`): main FAIL ("The path specified is too long."), new PASS.
- Unpack (`Unpack`, `CUnpackDialog`): with an external unpacker the target may be as long as Windows
  takes. Probe UNPACK-DLG-C300: main FAIL (no dialog - refused before it), new PASS; control
  UNPACK-DLG-ZIP300 (the ZIP plug-in, 300 units): refused on both, nothing unpacked.
- ZIP plug-in extraction target (`UnpackZIPArchive`): the plug-in keeps MAX_PATH. Probe
  ARC-EXTRACT-A250 (a 250-unit target, within the plug-in's limit): main FAIL (nothing extracted), new
  PASS.
- The core's folder picker callers (`src/salamdr3.cpp`, `src/dialogs2.cpp`, `src/execute.cpp`,
  `src/fileswn0.cpp`, `src/fileswn3.cpp`, `src/toolbar6.cpp`, `src/finddlg1.cpp`): heap buffers of
  `SAL_MAX_PATH_UTF8`; Find's Look in refuses (`IDS_TOOLONGPATH`) a pick that would not fit its field.
  Needs a real keyboard / the shell's picker: release checklist line.
- Hot path import (`src/cfgimport.cpp`): saltests feature 524 block - a 300-letter CJK path as name and
  path parses whole; the old MAX_PATH name limit gives TooLong (negative control).
- `SalGetTempFileName`, `PackExpArcDosName`, the rescue path's need, `CM_SAVECONFIG` (a 98 KB stack
  array became a heap buffer): by reading, built, saltests green.

### Checks after round 1

- Build (Debug x64): BUILD SUCCEEDED. saltests: 662,440 checks, 0 failed.
- Probe `-Only CFGC,ARC-EXTRACT,UNPACK-DLG,PACK-DLG,ARC-COPYSELTO`, new build: 19 PASS / 0 FAIL / 0 NOT
  DRIVEN. Main with the seam (`-Only CFGC,ARC-EXTRACT-A250,UNPACK-DLG,PACK-DLG`): CFGC-A300,
  ARC-EXTRACT-A250, UNPACK-DLG-C300, PACK-DLG-C300 FAIL; UNPACK-DLG-ZIP300 (control) PASS. Registry
  restored identical, nothing left running.
- The whole probe on the new build after round 1 (hidden desktop): 76 PASS / 0 FAIL / 0 NOT DRIVEN; then
  `-Only HAND -OldExe <main + seam>`: 10 PASS (HAND-OLDRECV-C600 refused, the mixed short pairs opened).
  Both in `probe/result_after.txt`; registry restored identical, nothing left running.

### Round 2 (independent agent, refute-first, 2026-12-22)

Round 1 fixes checked by reading, nothing broken found; saltests 662,440 / 0 failed. Findings:

- **M1 MUST** - a relative `-c` (and `config.reg`) found only in `%APPDATA%\Tandem Commander` was still
  measured in bytes: `curDir[MAX_PATH]` and `GetOurPathInRoamingAPPDATA` held MAX_PATH bytes, so a name of
  110 letters U+0159 (162 units, 272 bytes) was skipped and the start used the candidate beside the program.
  Fixed: `GetOurPathInRoamingAPPDATA(buf, bufSize)` (default MAX_PATH for the other callers), the start
  holds the candidate in a `CSalMaxPathBuffer` and checks it with `SAL_PATHFIT_EXTENDED`. New probe row
  CFGC-APPDATA-R110 (a file in the real `%APPDATA%\Tandem Commander`, removed afterwards; it names a key
  outside the program's root, so the import refuses it before the registry): main + seam FAIL ("Unable to
  open or read the configuration file", error 123, no name), new PASS (the import's refusal names the file).
- **N1** (severity 2, fixed) - the User Menu batch file's starting folder (`firstItemDir`,
  `src/mainwnd4.cpp`) was kept only when the first item had no Initial Directory (before 524: always the
  first item's folder). Now the first item's folder in the form Windows starts in, whatever its Initial
  Directory. Probe `-Only UM,CFGC`: 16 PASS.
- **N2** (severity 2, accepted) - Copy Selected To replacing a read-only target ends in an error box (the
  shell copy asks); nothing is lost (`srrFailedKept`, the temporary file deleted). Overwriting a read-only
  file without its own question would be the less safe choice.
- **N3** (severity 2, accepted) - every 7-Zip is treated as taking long paths, measured on 22.01 only;
  an old 7-Zip reports a failure by its exit code (nothing is deleted from the source unless it succeeds).
- **N4** (severity 3) and the other callers of the APPDATA helper - Inbox
  `appdata-folder-and-folder-shortcuts-in-maxpath-bytes` (`review:524`).
- **N5** - the hand-over duplicates the handle named in the shared list (same user and integrity level,
  size checked, strict parse): no finding.

Checks: build BUILD SUCCEEDED; saltests 662,440 checks, 0 failed.

### Round 3 (independent agent, refute-first, 2026-12-22)

Round 1 and 2 fixes checked by reading; hand-over, `-c`, external archivers, Copy Selected To, User
Menu, Compare Directories, the rescue path found sound; saltests 662,440 / 0 failed.

- **MUST-1** - Pack refused archive names of more than 259 bytes for every plug-in packer, though the
  interface hands an archiver plug-in built for 107 or later long archive names (097,
  `SalArchiveNameFitsHandler`) and pack into an existing archive already used that rule. Fixed:
  `PackPackerTakesLongName` (`src/pack3.cpp`) - an external archiver, or a plug-in unless it is loaded
  and built for an interface older than 107; a plug-in not loaded yet is checked again at the call
  (`CPluginData::PackToArchive` -> `PackArchiveNameFitsHandler`). Used by `PackNameLimit` and
  `CPackDialog::TargetLimit`. New probe row PACK-DLG-ZIP150 (the ZIP plug-in, `p.zip` in a 150-unit /
  366-byte folder): main + seam FAIL ("The path specified is too long."), new PASS (the archive holds
  both files); `-Only PACK-DLG` 4 PASS.
- **SHOULD-2** - the extraction target handed to an archiver plug-in stays MAX_PATH bytes. Not changed:
  the interface widened only the archive name (097), never `targetDir`, and the archiver plug-ins of
  the tree are not audited for it - widening it needs a version rule through a contract. FR-012 now
  says so; Inbox `archiver-plug-ins-extract-target-in-maxpath-bytes` (`review:524`).
- **NOTE-3** (severity 2, fixed) - a failed long-path mapping (low resources) ended a start with "too
  long path" even when no other copy ran. Now the request is refused only once a running copy is found
  (`src/tasklist.cpp`, `longBuilt`).

Checks: build BUILD SUCCEEDED; saltests 662,440 checks, 0 failed.

### Round 4 (independent agent, refute-first, 2026-12-22) - no MUST, no SHOULD

Round 3 fixes, the hand-over, the command line, Copy Selected To, Compare Directories, external
archivers, User Menu, the rescue path, the folder picker and every binding maintainer decision checked
by reading; saltests 662,440 / 0 failed; `result_before.txt` 20 FAIL rows, `result_after.txt` 88 PASS.
NOTEs only (severity 1-3), each to the Inbox (rule: a round with only severity 1-3 findings closes):

- NOTE 1 + 2 (hand-over: an elevated sender waits 5.5 s for a non-elevated receiver; handle reuse after a
  time-out, rejected by the strict parse) - `long-path-hand-over-elevated-sender-waits`.
- NOTE 3 (downgrade: an older build reading a value longer than its buffer) - not new in kind (the same
  for every value written whole since 097); recorded here only.
- NOTE 4 (Pack offers a bare name when the other panel's folder does not fit; as on main) -
  `pack-offers-bare-name-when-other-panel-folder-does-not-fit`.
- The display-only NOTEs of round 1's second opinion (progress line, archiver program name) -
  `progress-line-and-archiver-program-name-cut-at-fixed-bytes`.

### Checks before closing

- The whole probe on the new build (HEAD e7aa6a3de) with `-OldExe` (main + seam), hidden desktop:
  `probe/result_after.txt` - 39 rows, 85 PASS / 0 FAIL / 0 NOT DRIVEN (RUN and END lines), registry
  restored identical, nothing left running, fixture removed.
- Build BUILD SUCCEEDED; saltests 662,440 checks, 0 failed; `check_encoding.py --strict` TOTAL 0;
  `check_cp_calls.py` OK.
