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
