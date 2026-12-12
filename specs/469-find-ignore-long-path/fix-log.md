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

(First version; the in-place edit part was replaced in reviews 1 and 2 - see *Review*. Final: the
edit of an item shown cut opens empty, `EDTLB_DISPINFO::Cut`, `src/edtlbwnd.*`.)

- `src/common/salelbtext.h` (new, header-only, contract `contracts/elb-long-text.md`):
  `SalElbDisplayCopyU8` (whole, or cut at a whole letter - display only); first also
  `SalElbEditKeepsStored` (removed in review 2).
- `src/finddlg2.cpp` `CFindIgnoreDialog`: display through the helper instead of `strcpy`.
  `CFindOptionsDialog`: the inline display code replaced by the same helper.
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
  refusal - rows load / search.
- Find options (Find > Options > Manage): a name of 260-529 bytes (`ITEMNAME_TEXT_LEN`) was shown cut
  in the in-place edit since 468, and a changed text was stored cut (review 1, pre-existing, severity
  4). Fixed by the same rule (the edit opens empty) - probe row `options-rename` (300-byte name: the
  edit opens empty, `renamed469` + Enter stored whole).

## Review

### Review 1 (refute-first agent) - 1 MUST, 3 NOTE

- **M1** a *changed* text of the cut in-place edit of a long ignore item was stored cut (the keep-whole
  rule only caught an unchanged edit); reproduced by the reviewer: `edit-change SAVED FAIL - 258 bytes`.
  The same in Find options (pre-existing since 468). **Fixed**: `EDTLB_DISPINFO::Cut` (appended to the
  core-internal struct) - the owner reports a display that did not fit; `CEditListBox::OnBeginEdit`
  (the one entry of F2, a typed letter, a click on the selected item, `WM_USER_EDIT`, New is not
  affected) asks the owner first and opens no edit for such an item: `IDS_TOOLONGPATH` for path lists,
  `IDS_TOOLONGNAME` otherwise (existing strings, no translation change). The item's Expected allows
  "refuses or keeps the whole path". The keep-whole check stays as a second guard.
  Probe rows reworked: `edit-refused` (F2), `edit-char` (typed 'x'), `edit-new` (F2 on the short
  item still edits), `options-refused`. Probe **20 PASS / 0 FAIL**
  (`probe/result_after.txt`). The 468 probe on this build: **47 PASS / 0 FAIL**
  (`probe/result_ft468.txt`) - the other edit lists edit as before. saltests 657890 / 0 failed.
- The reviewer's negative control (HEAD with the keep-whole check removed and the 2*MAX_PATH refusal
  put back): the probe failed exactly `edit-keep SAVED` and `search RUN` - the rows detect those
  regressions.
- **N1** settings import still skips an ignore path of MAX_PATH bytes or more as incomplete: a refusal,
  not a cut; Altap / Open Salamander stored the list through MAX_PATH buffers, so such a value is a
  hand edit. Accepted (severity 1, no reachable loss).
- **N2** a cut row carries no mark: accepted (Clarifications: plain cut, as Find options); the in-place
  edit now says the path is too long.
- **N3** LF line endings of the new files in the working tree: converted to CRLF.

### Review 2 (refute-first agent) - 0 MUST, 1 SHOULD, 4 NOTE

- Confirmed: build current, saltests 657890 / 0, probe 20 / 0 on c4f98aaa, 468 probe 47 / 0; negative
  control (HEAD~1 = a2b4a15e) failed the four refusal checks (edit opened, `x` stored) - the rows
  detect a missing guard. Every way of starting an edit goes through `OnBeginEdit`; the other ten
  owners never set `Cut`.
- **S1** refusing the edit took away renaming a Find options item with a long name (before, F2 + typing
  replaced it whole). **Fixed**: the edit of an item shown cut opens **empty** instead of being refused
  (`CEditListBox::OnBeginEdit` puts no text into it when `Cut`): Enter on the empty edit and Esc save
  nothing (an empty edit is not saved since 465/468), a typed text replaces the item whole. No message
  any more (also answers N2, the repeated box). `SalElbEditKeepsStored` and its checks removed (N3:
  unreachable - and with an empty edit it would wrongly keep the old path if the user typed exactly the
  cut prefix). Probe rows: `edit-empty` (F2 opens empty, Enter: whole), `edit-char` (typing 'x' opens
  holding 'x', Esc: whole), `edit-replace` (F2, `probe469`, Enter: replaced), `edit-new` (a short item
  opens with its text as before), `options-rename` (300-byte name: empty edit, `renamed469` stored).
  Probe **23 PASS / 0 FAIL**; 468 probe **47 / 0**; saltests **657874 checks, 0 failed** (the 16 checks
  of the removed helper gone); encoding guard TOTAL 0.
- **N1** Validate's `WM_USER_EDIT` for an invalid long item now opens the empty edit (no second box).
- **N4** the header's Modify button, a click on the selected item and `WM_USER_EDIT` are covered by
  reading only (all call `OnBeginEdit`); F2 and a typed letter are driven.

### Review 3 (refute-first agent) - 0 MUST, 0 SHOULD, 4 NOTE

- Confirmed on 55ce6138: build, saltests 657874 / 0, encoding TOTAL 0, probe 23 / 0, 468 probe 47 / 0.
  Negative control (HEAD with `if (DispInfo.Cut) Buffer[0] = 0;` removed): 19 PASS / 4 FAIL - exactly
  edit-empty RUN + SAVED (Enter on the unchanged edit stored 258 bytes), edit-replace RUN,
  options-rename RUN. Every exit of the empty edit (Enter, Tab, focus loss, OK, Esc, F2, Cancel, the
  owner changing the list, a pasted too-long text) keeps the item; nine other owners never set `Cut`.
- N1 documents describing the superseded design (quickstart rows, research R2, tasks, fix-log *Fix*):
  updated.
- N2 `CFindIgnore::Load` still makes an item empty when `malloc` fails or `GetValue` fails after
  `GetSize` (a concurrent registry write) - as any read failure did before (severity 1): Inbox item.
- N3 a long ignore path holding `*` / `?` (a hand edit only) cannot be fixed in place - it opens empty;
  delete, switch off or retype. Accepted (the design).
- N4 the CHANGELOG entry: added at the close.

Only severity 1 findings left - the review rounds end here (maintainer rule: a round with only
severity 1-3 findings closes the run).
