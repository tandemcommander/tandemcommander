# Research: 529 - local long paths (FTP) and long new names (Batch Rename)

The record of the stopped run 282 is in `carried-282/research.md` (R1 sizes, R2 storage, R4 the
preview's texts stay valid; R3 and R5 are replaced below).

## R1 - The limit of a local path

- Decision: a local path is accepted when `SalPathFitsU8(path, SAL_PATHFIT_EXTENDED)` holds (UTF-16
  units with the prefix Windows adds in the long-path form: 4 for `C:\`, 6 for `\\server`, 0 for
  `\\?\` - at most 32,766) and every name it creates is at most 255 units (`SAL_PATHFIT_NAME`,
  `SalIsValidFileNameComponent`). Storage for the text: `FTP_MAX_PATH` / `SAL_MAX_PATH_UTF8`
  bytes (98,302 = 3 x 32,767 + 1), enough for any path that fits.
- Rationale: the maintainer's decision 1; the plug-ins open every local file through the `\\?\`
  form already (`FTPCreateFileU8` etc. via `SplU8ToWExtAlloc`, `SalCreateFileEx`).
- Alternatives: the classic limit in units (259) - fixes the byte counting but keeps the item's
  defect (a 300-unit folder); per-call exact sizing - more code, same result.

## R2 - One rule for joining a folder and a name

- Decision: new header-only functions in `src/common/salpathfits.h`:
  - `SalPathJoinUnitsU8(dir, name)` - units of `dir` + the backslash `SalPathAppend` adds (when
    `dir` is not empty and does not end in `\`) + units of `name`;
  - `SalPathJoinFitsU8(dir, name)` - that joined path fits `SAL_PATHFIT_EXTENDED` (the prefix is
    decided by `dir`);
  - `SalPathNameRoomU8(dir)` - units a single name may take after `dir`: `min(255, limit - joined
    folder)`, 0 or less when nothing fits.
  `saltests` checks them (drive, UNC, `\\?\`, trailing backslash, empty folder, surrogate pairs,
  the exact edges 32,766 / 32,767, names 255 / 256).
- Rationale: the FTP disk thread and Batch Rename ask the same question; the rule is pure and must
  be tested (282's review 2 SHOULD: `RenNameFitsPath` / `RenU16Units` had no tests).
- Alternatives: separate helpers in each plug-in (282's state) - untested, two answers.

## R3 - The FTP disk work and its buffers

- Finding: `CFTPDiskWork` (`operats.h`) holds `Path[MAX_PATH]`, `Name[MAX_PATH]`; `InitDiskWork`
  (`operats3.cpp`) cuts both (`lstrcpyn`, whole-character cut, `TooLong` / `NameCut`); the disk
  thread (`operats5.cpp`) copies the work into a stack `localWork`, joins into `fullName[MAX_PATH]`,
  `srcPath[MAX_PATH + 10]`, `delPath[...]`, `fileName[MAX_PATH]`; `CFTPFileToClose::FileName
  [MAX_PATH]`; the data connection's `TgtDiskFileName[MAX_PATH]` (`datacon.h`); the error solver
  (`operats1.cpp` `SolveErrorOnItem`) shows `diskPath` / `diskName` of `MAX_PATH`; the explore of a
  local target (`operats6.cpp`) and source (`operatsa.cpp`) join into `MAX_PATH`.
- Decision:
  - `CFTPDiskWork::Path` / `Name` become heap-owned `char*` (constructor NULL, destructor frees,
    `SetPathName(path, name)` duplicates with room for the automatic rename's suffix);
    `CopyFrom` deep-copies them for the copy-in and leaves them out of the copy-back (the owner
    never reads them after the work - checked: only `operats3.cpp` / `datacon1.cpp` write them);
    a failed allocation fails the item with `ITEMPR_LOWMEM`.
  - `TooLong` = the joined path does not fit (R1); `NameCut` disappears (nothing is cut any more).
    A create work that does not fit still goes through the existing "cannot create" path (the
    user's choice: ask / autorename / skip), so the automatic rename can shorten the name.
  - The disk thread's `fullName` / `nameBackup` are allocated once per thread
    (`FTP_MAX_PATH`); the other joins (`DoListDirectory`, `DoDeleteDir`, `DoDeleteFile`,
    `DoOpenFileForReading`, `CFTPFileToClose`) use `CFTPHeapBuf` / a heap string of the exact
    joined size; a listed name is converted through the heap (`SplWToU8Alloc`), not `3 * MAX_PATH`.
  - `TgtDiskFileName` becomes a heap string; `TgtDiskFileNameTooLong` = it does not fit (R1).
  - `SolveErrorOnItem`'s `diskPath` / `diskName` become `CFTPHeapBuf(FTP_MAX_PATH)` like its
    `ftpPath` / `ftpName`.
- Rationale: the stack of the disk thread stays small; one allocation per thread, not per write.
- Alternatives: `char Path[FTP_MAX_PATH]` members - 200 KB per work object, copied twice per
  disk operation and the stack `localWork` would overflow the disk thread's stack.

## R4 - The automatic rename of a local file or folder

- Finding: `DoCreateDir` / `DoCreateFile` compute `rest` in bytes against `PATH_MAX_PATH` (248) /
  `MAX_PATH` and shorten with `SplU8WholePrefixLen` in bytes.
- Decision: `room = SalPathNameRoomU8(folder)` units; the suffix " (n)" counts its units; the kept
  part is `SalNamePrefixBytesU8(name, room - suffixUnits, bytes)` (whole characters,
  `salmaskname.h`); nothing left -> "file name is too long" as today. A folder keeps the classic
  directory-specific limit only where Windows has one: `CreateDirectoryW` in the `\\?\` form has
  none beyond the path limit, so `PATH_MAX_PATH` goes.
- Rationale: FR-003; the maintainer's decision 1 ("the limit Windows has at that place").

## R5 - Batch Rename: the walk of subfolders

- Decision: `LoadSubdir` becomes a loop over an explicit heap stack of folders (each entry: its
  path, its find handle), no depth guard (the clarification of 2026-12-22); a folder whose path
  does not fit R1 is refused with the existing "Unable to read directory because of too long path
  name" (Skip / Skip all / Cancel). Replaces 282's recursion with `REN_MAX_DEPTH` 1024.
- Rationale: standing rule 528 (4,000 nested folders overflowed the stack); a 32,766-unit path
  holds ~16,000 levels.

## R6 - Batch Rename: the regular expression

- Finding (282 review 2 MUST 1): `CRegExp::RegExec` catches `EXCEPTION_STACK_OVERFLOW` without
  `_resetstkoflw()`, so the guard page is gone and the next overflow kills the process; `RESubst`
  loops `while (RegExec(...))` without looking at `GetState()`.
- Decision: the handler calls `_resetstkoflw()` (outside the `__except` filter, as the CRT
  requires: after the block); `RESubst` returns the error (-1 -> the item's error box with the
  expression's own text "stack overflow", `GetLastErrorText()`) when the state after `RegExec`
  is an error; the preview shows the same error in the cell.
- Alternatives: a bound on the input length (would refuse long names that work); a separate thread
  with a larger stack (`separateThread`) - still bounded by chance.

## R7 - Batch Rename: manual mode's lines

- Finding (282 review 2 MUST 2): the multi-line edit wraps a line longer than 1,024 units into
  display lines; `Validate`, `GetEditLineU8` and the caret sync count display lines.
- Decision: the manual text is read whole (`GetWindowTextW`) and split at CR LF (a lone CR or LF
  counts as a break as well, the soft-break marker CR CR LF never occurs because `EM_FMTLINES` is
  off) into real lines: `CManualLines` (heap array of line starts in the UTF-16 text);
  `Validate` counts them (trailing empty lines ignored as today), `GetManualModeNewName` and the
  preview take line *i*; the error cursor uses the real line's start offset (`EM_SETSEL` by
  characters). Rebuilt when the edit changes (`EN_CHANGE`), not per item.
- Alternatives: `EM_FMTLINES` soft-break markers - changes the text the user sees.

## R8 - Batch Rename: the patterns and their storage

- Decision: `NewName`, `SearchFor`, `ReplaceWith` of `CRenamerOptions` hold `REN_MAX_PATTERN` =
  `SAL_MAX_PATH_UTF8` bytes (the options live in a global and in the heap dialog; never on a
  stack); `CRenamer::ReplaceWith` and the compile buffers of the search become heap; the combo
  boxes limit typing to 32,767 units (`CB_LIMITTEXT`) and refuse at transfer when the UTF-8 does
  not fit (`WinLibSetTextLimit`). "Refused as today" (FR-009) means the same two guards that
  stop a pattern today at 519 units, now at 32,767 units.
  Storage (`contracts/registry-values.md`): a value that fits the old limit (`NewName` /
  `SearchFor` < 520 bytes, `ReplaceWith` < 260 bytes) is written under its old name and the long
  name is deleted; a longer one is written under `<old name> Long` and the old name is deleted.
  Loading reads the old name first, then the long one. Histories the same per index.
- Rationale: standing rule 525; FR-009 / FR-010. An older build then reads its default (options)
  or the history up to the long entry - never a cut or failed value.

## R9 - Batch Rename: the panel folder (Root)

- Decision: `Root` holds `REN_MAX_NAME` bytes (heap dialog); `menu.cpp` asks the panel path with a
  heap buffer of `SAL_MAX_PATH_UTF8` and refuses only when it does not fit R1 (`IDS_TOOLONGPATH`
  as today); `CRenamer` / the preview take `const char*` + length instead of `char (&)[MAX_PATH]`.
- To verify while implementing: `GetPanelPath` fills a larger buffer with a long panel path (the
  core's panel paths are heap since 525).

## R10 - What stays out

- View (F3) of an FTP file whose disk-cache copy is longer than 259 bytes: refused by the core's
  plug-in service `AllocFileNameInCache` (byte rule kept for plug-ins on purpose by feature 260,
  `src/zip.cpp`); changing it is a plug-in contract question - an Inbox item (source
  `leftover:529`), not this feature.
- The remote (server) side of FTP paths: feature 528.
