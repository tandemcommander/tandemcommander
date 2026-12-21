# Fix log - 516 drop long names

Backlog item `drop-onto-user-menu-bar-command-line-or-viewer-long-names` (merged with
`paste-and-drop-of-our-own-files-keep-a-code-page-fallback`).

## Maintainer decisions (item `## Decisions`)

- Lengths follow Windows (UTF-16 units, Windows' limit at the place) - binding: every new limit is
  `< SAL_MAX_PATH_W` (32,767) units; the command line also keeps its own text limit (the system
  shell's command length); a plug-in FS path keeps the plug-in interface's `MAX_PATH` after its name.
- One feature, never split - binding: all five targets plus two sites found on the way done here.
- Ten attempts / ten review rounds - not followed as a decision (it is about the procedure, SKILL.md
  step 3.0); the batch's local instructions of 2026-12-20 apply the same counts to this run.

## Measurement before (HEAD eb5178e6a)

`probe/measure.cpp` - the branches copied verbatim from HEAD into a scratch program (MSVC, `cl /GS-
/Od measure.cpp shell32.lib`; drag & drop itself cannot be driven on the hidden desktop):

```
1 toolbar5 narrow 400 bytes: canary after copy = "aaaaaaaaaaaaa" (OVERWRITTEN)
2 toolbar5 wide 87 CJK (92 units, 266 UTF-8 bytes): fallback CP_ACP -> "C:\T\???????????????..." (92 bytes)
3 editwnd wide 300 units: accepted = 0
4 viewer3 DragQueryFileW: real length 300, returned 259, buffer holds 259 units (cut = YES)
```

Case 4 used the real `DragQueryFileW` on an in-process HDROP. By reading: `CCopyMoveRecord::AllocChars`
(wide: `CP_ACP` fallback; narrow: raw bytes) reached on low memory.

Found while measuring (fixed here, severity 5 or less):
- F1 `toolbar5.cpp` `Drop`: the file-name part copied into `char name[MAX_PATH]` and the `$`
  doubling into `buff[MAX_PATH]`, both unbounded (a long name or many `$` overwrote the stack).
- F2 `stswnd.cpp` `GetDirFromDataObject` (directory line): the same `CP_ACP` fallback; a narrow list's
  code-page bytes taken as UTF-8.
- F3 `stswnd.cpp` `Drop`, dropped *text*: Unicode text converted into the code page
  (`ConvertAllocU2A`) and handed to the panel, which takes UTF-8 - a path with a letter outside the
  code page became another path; code-page text taken as UTF-8.
- F4 `toolbar5.cpp`: dropping onto an existing button whose program name is 260+ bytes - the
  expanded name and the remembered drop-target name were `MAX_PATH` buffers (the expansion refused,
  so it was "not a drop target").
- R4 (measured, `probe/measure_after.cpp`): an edit control given `EM_REPLACESEL` beyond its text
  limit inserts only what fits - limit 100, text 10 + inserted 200 -> 100 units: a dropped path would
  be cut by the command line's limit.

## What changed

- `src/common/salclip.{h,cpp}`: `SalDropFilesFirstPathU8` (bounded by the block; whole list
  validated by `SalScanDropFiles`; `pFiles >= sizeof(DROPFILES)`; wide taken as is, narrow decoded
  from the code page with `MB_ERR_INVALID_CHARS` - invalid bytes refuse; `< 32,767` units; heap UTF-8
  / WTF-8) and `SalEditInsertFits`.
- `src/shellib.{h,cpp}`: `SalGetDropFirstPathU8(IDataObject*)`; `CCopyMoveRecord` without fallbacks,
  `Failed` flag, `AddCopyMoveRecord` refuses the whole paste / drop.
- `src/toolbar5.cpp`: heap path, name part a pointer, `$` doubling into `2 * len + 1` bytes, heap
  `HitFileName` / `DropTargetFileName` (`SAL_MAX_PATH_UTF8`, allocated once), too long -> posted
  message.
- `src/editwnd.cpp`: heap path; archive real path in units; plug-in FS path keeps its contract;
  no code-page fallback for disk / archive paths; `InsertText(..., wholePath)` refuses a path that
  does not fit the field limit.
- `src/viewer3.cpp`: `DragQueryFileW` length first, heap, no ANSI fallback, too long -> box (the
  viewer's own `WindowProc` counts it, feature 515).
- `src/stswnd.cpp`: `Buffer` heap `SAL_MAX_PATH_UTF8`; reader; text route UTF-8.
- `src/consts.h`, `src/mainwnd3.cpp`: `WM_USER_DROPTOOLONG` (`WM_APP + 431`) - the main window shows
  "The path specified is too long." after the drop (a box inside `IDropTarget::Drop` would hold the
  drag source, Explorer, until closed). Existing text `IDS_TOOLONGPATH`; no new UI string, no dialog
  change - no `.slt` refresh.

## Measurement after

`probe/measure_after.cpp` compiled with `src/common/salclip.cpp` + `salunicode.cpp`:

```
1 narrow 400 bytes: result 0, length 400, heap copy, nothing written to a fixed buffer: PASS
2 wide 87 CJK: result 0, 266 UTF-8 bytes, round-trips to the dropped name: PASS
3 wide 300 units: result 0, length 300: PASS
B 32,766 units -> 0, 32,767 units -> 2: PASS
M offset into the header -> 1: PASS
R4 edit limit 100, text 10 + inserted 200 -> 100 units (the edit CUT the inserted text)
failed: 0
```

Negative control: the same harness against a copy of `salclip.cpp` with the `pFiles` check removed
and `>=` turned into `>` at the limit: `B ... 32,767 units -> 0: FAIL`, `M ... -> 0: FAIL`, failed 2.
The first saltests version of the header-offset row did not fail under that mutation (the header was
zero, so the list read as empty) - the row now puts text into the header (`pt.x`), and both the
harness and saltests check that the bare scan takes it as a list.

## Checks

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)` (two `strict-probe-rejects-wtf8`
  hits on the code-page decode suppressed with the reason: a narrow DROPFILES list is decoded from
  the ANSI code page, not a UTF-8 probe).
- `.\build.cmd` -> `BUILD SUCCEEDED` (no warning in a changed file).
- `saltests` -> `661936 checks, 0 failed` (new: `TestDropFirstPath516`).
- After the review-1 fixes: `check_encoding --strict` `TOTAL: 0`, `.\build.cmd` `BUILD SUCCEEDED`,
  `saltests` `661956 checks, 0 failed` (new rows: `SalUMDropItemTexts` 259/260-byte boundary with `$`
  doubling and a CJK name, `SalEditInsertFits`, `SalAcpToU8AllocStrict`, `SalScanStringList`).

## Not driven (owed to a person - release checklist)

Drag & drop needs a real mouse and the clipboard is shared with the maintainer's session; a
`WM_DROPFILES` HDROP must be allocated in the target process (feature 102). NOT DRIVEN:
- drag `C:\T\` + 87 Chinese letters and a 300-character path from Explorer onto the command line
  (whole path inserted), the internal viewer (that file opens) and - a folder - the directory line
  (the panel changes to it);
- the same two onto the user menu bar: "The path specified is too long." after the drop, no button
  (they do not fit the user menu's 259 bytes); a short path still becomes a button;
- a path that does not fit the command line: "The path specified is too long." after the drop, the
  line unchanged.

## Findings fixed on the way

F1-F4 above (severity 3-5), with the shared reader's saltests rows and the before / after harness.
Review rounds: `CUserMenuItem::Set` freed nothing on a partial failure and a dropped item was added
without `IsGood()` (severity 3); the user menu tooltip `lstrcpy` into `TOOLTIP_TEXT_MAX` and the
80-byte button text cut inside a letter (severity 3, review 2 round); the narrow pre-check under the
UTF-8 code page (N-a, severity 2).

## Review

### Review 1 (independent agent, refute-first)

- **MUST M1**: the user menu bar accepted a name / command longer than the user menu holds:
  `dialogs4.cpp` copies an item into `CEditListBox::Buffer[MAX_PATH]` with `strcpy` (overflow when
  the configuration page opens), `mainwnd4.cpp` `ExpandCommand2` cannot run it, and the registry load
  in `mainwnd2.cpp` drops it after a restart. **Fixed** (option a): the drop is refused with
  `IDS_TOOLONGPATH` when the name or the `$`-doubled command does not fit 259 bytes - pure rule
  `SalUMDropItemTexts` (salclip) with saltests rows; the message is posted
  (`WM_USER_DROPTOOLONG`) so it never shows inside the OLE drop. Deviation from "lengths follow
  Windows" for this one target, recorded in spec FR-004 / Assumptions and logged on the umbrella item
  `259-byte-limits-kept` (which lifts the user menu's byte limits).
- N1 (directory line fake real path read with `strlen` on unbounded global memory): fixed, bounded by
  `GlobalSize` / `strnlen`.
- N2 (viewer decodes a wide name leniently - a lone surrogate becomes WTF-8): accepted, that is the
  core's name encoding (066).
- N3 (user menu bar hit test kept a stale name of the previous item): fixed, a failed expansion
  clears the paste index.
- N4 (release checklist lines): added at closing.
- N5 (plug-in FS path limit of the command line kept at `MAX_PATH`): accepted, the plug-in contract.
- `CUserMenuItem` creation now checks `IsGood()`, and `CUserMenuItem::Set` frees partial allocations
  on failure (found while fixing M1, severity 3).

### Review 2 (independent agent, refute-first)

Re-ran the measurement (all PASS) and the negative control (2 mutations caught); saltests and the
encoding guard green.
- **MUST M2**: review 1's fix refused a dropped file whose name or command did not fit the user menu's
  259 bytes - `C:\T\` + 87 CJK (92 units, 266 bytes) was still refused, against the binding decision
  "lengths follow Windows: UTF-16 units, never UTF-8 bytes". **Fixed** (fix attempt 2 of this
  finding): the user menu itself now keeps such an item whole -
  - `SalUMItemTextFits` (salclip): fewer than `SAL_MAX_PATH_W` UTF-16 units; `SalUMDropItemTexts`
    uses it (each doubled `$` adds a unit);
  - `src/mainwnd2.cpp`: name and command loaded into `USRMNU_TEXT_SIZE` (= `SAL_MAX_PATH_UTF8`) heap
    buffers - a longer value was skipped (the button gone after a restart); low memory leaves the
    menu as it is instead of emptying it;
  - `src/dialogs4.cpp`: the command check counts units (`SalU8TextFits(…, MAX_PATH)` was bytes), the
    command field's limit is `SAL_MAX_PATH_W - 1` units, the list text is copied with
    `SalElbDisplayCopyU8` and `Cut` (the `strcpy` overran the list's `Buffer[MAX_PATH]`; a cut name
    opens the in-place edit empty, feature 469, so it is never stored cut);
  - `src/mainwnd4.cpp`: `ExpandCommand2` expands the command into a heap buffer; the command line is
    a heap buffer that holds any command Windows takes; `CheckIfCanBeExecuted` gets UTF-16 unit
    lengths (its limits are Windows' character counts; UTF-8 bytes refused CJK commands early); the
    failure message shortens the command at whole characters (`SalU8EllipsizeMiddle`; the byte cut
    could split a letter);
  - `src/salamdr3.cpp`: the icon reader expands the command whole and `CUserMenuIconData` keeps it on
    the heap (`strcpy_s` into `UMCommand[MAX_PATH]` would have ended the program);
  - `src/toolbar5.cpp`: the tooltip expands the command whole and clamps both texts with
    `CopyToolTipAnswer` (`lstrcpy` could overrun `TOOLTIP_TEXT_MAX`); the button text is cut at a
    whole letter (`lstrcpyn` at 80 bytes could split one);
  - settings import (`SalCfgImpParseUserMenu`, new `maxNameCmd`): names and commands are accepted up
    to the loader's `USRMNU_TEXT_SIZE`, the other fields keep `maxPath`.
  Spec US1 / FR-004 / Assumptions corrected (the review-1 deviation is withdrawn); the line logged on
  `259-byte-limits-kept` is followed by one saying so.
  Checks: `.\build.cmd` `BUILD SUCCEEDED`; saltests `661965 checks, 0 failed` (new: the unit boundary
  32766 / 32767 with `$` doubling, 3- and 4-byte letters, the 87-CJK drop, the import's
  `maxNameCmd`); `check_encoding --strict` `TOTAL: 0`. Scratch check `probe/um_check.cpp` (built
  by `probe/um_check_build.cmd` against the branch's `salclip.cpp`): 4 PASS; negative control (the
  rule mutated back to `strlen < MAX_PATH`): 3 FAIL - the check catches a byte limit.
- **S1** (the drag cursor promised a drop the bar refused): gone with M2 - the drag check and the drop
  now share Windows' limit (only a path with `$` signs within a few units of 32,767 differs).
- N-a (narrow pre-check `bytes >= 2 * SAL_MAX_PATH_W` wrong for the UTF-8 system code page): fixed -
  the pre-check is `3 * SAL_MAX_PATH_W` (only a bound before the `int` conversion; the units decide);
  saltests row: 22,000 CJK letters under code page 65001 are taken whole. After it: `BUILD
  SUCCEEDED`, saltests `661968 checks, 0 failed`, encoding `TOTAL: 0`.
- N-b (a multi-file drop with a huge first path says "too long"): accepted, cosmetic.
- N-c (a failed `GetItemInfo2` keeps the old hit): accepted, very unlikely.
- N-d (every DragOver scans the whole list): accepted, normal selections are short.
- Left with `259-byte-limits-kept` (fields a drop does not set): arguments (`USRMNUARGS_MAXLEN`
  bytes), initial directory and icon (`MAX_PATH` bytes), a name typed in the configuration list (the
  shared list's buffer).

### Review 3 (independent agent, refute-first) and a second opinion on f6f32b2b3

Review 3: **no MUST**; it enumerated every user of an item's `ItemName` / `UMCommand` (registry
load and save, configuration page, run, icon, hot keys, menu popup, Find window's user menu, tooltip,
button text, import; plug-ins do not see user menu items) - all whole except the ones below. A
second opinion (`codex exec -s read-only`, input only; the tree was unchanged after it) found the
same S2 plus low-memory paths and two small limits. Each claim was checked in the code; done:
- **S1** (the Icon button of a dropped long command refused to open, "Expanded string is too
  large"): the command is expanded whole (`CSalMaxPathBuffer`); one the icon dialog's `MAX_PATH` file
  field cannot take opens the dialog without a suggested file (`src/dialogs4.cpp`).
- **S2** (new with f6f32b2b3: a failed 98 KB buffer at startup left the menu empty and the exit save
  erased the stored one; the old per-item low-memory break cut it the same way): `UserMenuNotLoadedWhole`
  in `src/mainwnd2.cpp` - set by all three low-memory exits of the load, the save then leaves the
  stored user menu untouched for the session.
- **S3** (settings import: an unquoted command over `MAX_PATH` bytes was cut at a byte and reported
  as a missing program): such a command is not checked, as the quoted branch already did
  (`CfgImpFlagCommand`).
- N1 (import report labels cut inside a letter): `CfgImpStripAmp` trims to a whole letter.
- Second opinion: `CUserMenuItems::LoadUMI` destroyed the items first and added unchecked copies -
  now all copies are made first and replace the items only when every one exists (configuration
  OK / settings import can no longer empty or cut the menu for lack of memory); the import parser
  counted a half-copied item (NULL texts later compared with `strcmp`) and returned 0 items "read
  whole" when its array failed - both report stop reason 3 now and the import's plan refuses
  (Replace would have dropped the rest); `CheckIfCanBeExecuted` now counts the batch line's
  `call ` prefix; Browse on the user menu's command field checks the picked file in UTF-16 units
  (the field's own limit, `SAL_MAX_PATH_W - 1`), other fields keep `MAX_PATH` bytes.
- Accepted: N2 (the loader takes up to 98,300 bytes of any text, the page refuses a command of
  32,767+ units - only a hand-edited or imported value; nothing lost, the page says why); N3 (an
  older build skips an item over 259 bytes and its save drops it - recorded in CHANGELOG); N4 (the
  long button after a restart, the configuration page and the run are not driven on the hidden
  desktop - a line of the release checklist); a registry read that fails for lack of memory is
  still read as a damaged item (feature 268) - outside this item, pre-existing.
Checks after these fixes: `.\build.cmd` `BUILD SUCCEEDED` (one earlier run failed while the reviewer
held the build tree; repeated green), saltests `661968 checks, 0 failed`, `check_encoding --strict`
`TOTAL: 0`.

### Review 4 (independent agent, refute-first, focused on 76b20215d)

**No MUST.** Re-ran saltests (`661968 checks, 0 failed`) and the probe with its negative control
(`um_ok` 4/4 PASS, `um_neg` 3 FAIL). Confirmed `LoadUMI` ownership, the import's stop reason 3 (the
plan fails, `PlanFailed`, a Replace never runs on a partial source), `BrowseCommand`'s field check,
`CfgImpFlagCommand` / `CfgImpStripAmp`, `ExpandCommand2`'s `call ` count, and the drop targets.
Fixed:
- **S1** (opening Configuration with too little memory: the page's failed copy left its list empty,
  OK copied the empty list back and the exit save stored it - on `main` the same gave a partial menu):
  the page remembers `CopyFailed` and OK then keeps the menu as it was (`src/dialogs4.cpp`,
  `src/cfgdlg.h`).
- **N1** (`LoadUMI`'s second phase added the copies one by one after `DestroyMembers` - a failed growth
  cut the menu): the copies are appended in one all-or-nothing step and only then the old items are
  deleted.
- **N2** (a failed copy back on OK was silent): a low-memory message is shown; the menu stays.
Accepted: N3 (after a partial load the session's user menu changes are not saved - the stored menu
wins over this session's edits; low memory only, a `TRACE_E`); N4 (the icon dialog's own
`MAX_PATH` file field gets no suggestion for a longer command - its field belongs to
`259-byte-limits-kept`; it used to refuse to open).
Checks after the fixes: `BUILD SUCCEEDED`, saltests `661968 checks, 0 failed`, encoding `TOTAL: 0`.

### Second opinion (`codex exec -s read-only`, input only; `agy` was at its quota)

Every claim was checked in the code; fixed:
- the command line's CF_HDROP route allocated `l + 2` bytes for a plug-in FS-looking name that the
  plug-in may then write `MAX_PATH` bytes into -> such a name needs `l < MAX_PATH` and gets a
  `2 * MAX_PATH` block;
- text drops onto the command line and the directory line, and the fake real path, read global
  memory without a bound -> bounded by `GlobalSize`; their `STGMEDIUM`s are now released;
- the paste / drop into a folder (`ProcessClipboardData`) parsed the data and map blocks without
  checking they end inside their memory -> `TryCopyOrMove` validates both first (`SalScanDropFiles`,
  `SalScanStringList`); a record whose name cannot be decoded strictly is refused, not guessed
  (`SalAcpToU8AllocStrict` behind `LegacyAToU8Alloc`), and a record is freed when the array cannot
  take it;
- the directory line's drag check read into a 520-byte buffer -> heap `CheckBuffer` of
  `SAL_MAX_PATH_UTF8`.
Accepted: a refused copy / move still falls back to the shell's own drop target (it uses the real
data, not our guess - review 1 agrees); an odd `pFiles` offset (unaligned wide list) works on x64
and the shell itself never produces one.
