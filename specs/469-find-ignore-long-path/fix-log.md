# Fix log - 469 long paths in Find's ignore list

Backlog item `the-find-ignore-list-copies-a-path-longer-than-259-bytes` (severity 7, review:468).
No maintainer decisions on the item.

## Measurement before (main dfb64651, Debug x64)

Probe `probe/find469_probe.ps1` (written for this feature, hidden desktop):

```text
powershell -File tools\run_on_hidden_desktop.ps1 -Log <work>\result_before.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File <work>\find469_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label before"
```

Result `probe/result_before.txt`: 5 PASS / 9 FAIL.

- **log** (the item's route): a folder of 150 CJK letters (495 bytes) with ListDirectory denied; Find,
  Find log, Ignore, OK; Options > Ignore opened and confirmed. At the exit
  `handles.cpp 889: Called from edtlbwnd.cpp 165: Error in function DeleteObject` - the
  `strcpy(dispInfo->Buffer, item->Path)` wrote 236 bytes past `CEditListBox::Buffer[MAX_PATH]` over the
  list box's members (its font handles); the program hung on the box (ended by the probe); the path
  was never saved. **The defect is reachable and confirmed.**
- **load**: an ignore path of 496 bytes in the configuration: at the start
  `Error Loading Configuration - (234) More data is available`. `CFindIgnore::Load` reads the value
  into `char path[MAX_PATH]` - the item's premise ("the configuration loader keeps the path as a heap
  string of any length") is wrong; the item became an empty path and was saved empty at the exit
  (the user's path lost).
- **search**: ignore items `<648-byte path>` + `ign469`, Find `*469.txt` with `sub\a469.txt` and
  `ign469\b469.txt`: found **0** - the emptied item is prepared as `\` and ignores every subfolder.
  By reading, `CFindIgnore::Prepare` also refused a path of 2*MAX_PATH bytes or more and then the
  whole ignore list was dropped for the search (`char buff[3 * MAX_PATH]`).
- **edit-new** (control): the in-place edit replacing the text still saves: PASS.

Two expectations of the before run were wrong in the probe and corrected afterwards (no row's verdict
on main depends on them): the list box counts one more row (the empty "new item" row: 4 / 3 rows, not
3 / 2), and the Find log names the folder without a trailing backslash (495 bytes, either form is
accepted). On main the rows still fail for the defects above: log END (the DeleteObject box), log
SAVED (not saved), load / edit-keep RUN (the start box) and SAVED (empty), search RUN (0 found).

## Fix

- `src/common/salelbtext.h` (new, header-only, contract `contracts/elb-long-text.md`):
  `SalElbDisplayCopyU8` (whole, or cut at a whole letter - display only) and `SalElbEditKeepsStored`
  (an edit handed back equal to the cut display keeps the stored text).
- `src/finddlg2.cpp` `CFindIgnoreDialog`: display through the helper instead of `strcpy`; an unchanged
  edit of a long item keeps the whole path. `CFindOptionsDialog`: the inline 468 code replaced by the
  same helper (same behaviour: `strlen > MAX_PATH - 1` and equal to the trimmed copy).
- `src/find.cpp` `CFindIgnore::Load`: `GetSize` + a heap buffer of the value's size (no limit); a
  missing value stays an empty item as before. `CFindIgnore::Prepare`: a heap buffer of the path's
  length + 3, no 2*MAX_PATH refusal.

## Checks

- `.\build.cmd` -> BUILD SUCCEEDED.
- `saltests.exe` -> `saltests: 657890 checks, 0 failed` (main 657848; +42 of `elb469_tests.inc`).
- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- clang-format: the new files formatted; `find.cpp` / `finddlg2.cpp` keep only their older findings.
- Probe after: `probe/result_after.txt` **14 PASS / 0 FAIL**, registry restored identical, fixture
  removed. The edit showed 116 units / 258 bytes (whole letters, a prefix of the path); search found 1
  (the 648-byte item loads and no longer switches the list off).

## Other edit-list owners (enumerated: `strcpy|lstrcpyn(dispInfo->Buffer`)

- User menu (`dialogs4.cpp`): `strcpy` of `ItemName` - loaded into `MAX_PATH` bytes
  (`mainwnd2.cpp`), edited through the list (<= 259 bytes, 468), the item dialog's field: bounded.
- Packers / unpackers titles and extensions (`dialogsp.cpp`): short texts of the packer tables.
- Highlighting / Viewers / Editors masks (`dialogs4.cpp`, `dialogs5.cpp`): `lstrcpyn(..., MAX_PATH)`
  without a whole-letter trim, but the masks are loaded into `MAX_PATH` bytes (`salamdr2.cpp`) and
  edited only through the list - no longer value reaches them. Not changed (no reachable defect).
- `dialogse.cpp`: not built. Archiver auto-configuration (`packac.cpp`): its own Inbox item from 468
  (`the-archiver-auto-configuration-folder-list-shows-a-259-byte`), not touched.
- Settings import (`cfgimport.cpp`): an ignore path of `MAX_PATH` bytes or more is skipped as
  incomplete - a refusal, not a cut; left.

## Findings fixed on the way (severity 5 or less)

- (part of the item's own scope once measured) the loader's 260-byte read and `Prepare`'s 520-byte
  refusal - rows load / edit-keep / search.

## Review

(below)
