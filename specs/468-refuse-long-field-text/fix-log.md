# Fix log - 468-refuse-long-field-text

Backlog item `core-dialog-fields-and-list-edits-cut-a-long-name-at-a-whole` (severity 6, leftover:465).
No maintainer decisions (the item has no `## Decisions`).

## Measurement before (HEAD0 = 992298da, main)

- `.\build.cmd` (up to date), then on the hidden desktop:
  `tools\run_on_hidden_desktop.ps1 ... specs\465-window-text-reads\probe\wt_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Only limit-elb`
  - `limit-elb-cjk100 RUN INFO typed 100 units / 300 bytes into the in-place edit, Enter, Configuration OK; asked: nothing`
  - `limit-elb-cjk100 SAVED INFO the item's name in the registry after the exit: ... (86 units), the typed name: False`
  - registry restored, identical.
- Code at HEAD0: `CTransferInfo::EditLine(char*)` ttDataFromWindow -> `SalWToU8Truncate` (cut at a whole
  letter); `CEditListBox::OnSaveEdit` -> `SalGetWindowTextU8(edit, buf, MAX_PATH)` (cut); every caller
  of `OnSaveEdit` ends the edit afterwards whatever the result.
- Audit of the 37 core `EditLine(char*)` sites: research.md R2 (8 fields read in `Transfer` without a
  whole-text check).

## speckit-analyze

0 CRITICAL, 0 HIGH; two LOW (C1: 251's unused-field exception kept by its own guard - checked in
review; U1: the out-of-memory path keeps 465's empty buffer) - accepted.

## Implementation

- `src/common/winlib.cpp` `CTransferInfo::EditLine(char*)` (INSIDE_SALAMANDER): the wide text measured
  whole (`SalWTextFitsU8`); does not fit -> `WinLibStrings[WLS_TEXT_TOO_LONG]` message (owner: the
  dialog), `ErrorOn`, the buffer not written. `WinLibStrings` 101 -> 256; `SetWinLibStrings` takes an
  optional third text (`salamdr1.cpp` passes `LoadStr(IDS_TEXTTOOLONG)`; translator keeps its call).
- `DlgItemTextFitsU8(..., int msgID = IDS_TOOLONGPATH)`.
- `Validate` checks added (research.md R2): Enter network password (user, password), Pack (new
  `Validate`, archive name), Copy/Move More (name mask, always stored), Command Shell page (program
  path, arguments), Main Window page (title bar prefix).
- `src/edtlbwnd.*`: `OnSaveEdit(HWND focusTo)` measures the edit whole (`SalWindowTextFitsU8(edit,
  MAX_PATH)`); not fitting -> nothing to the owner, `EditRefused`, one posted `WM_USER_EDTLB_TOOLONG`
  (WM_APP + 429, reserved in consts.h); Enter / Tab / a click in the list / `EN_KILLFOCUS` / a header
  command keep a refused edit open; the handler releases a mouse capture, shows the message
  (`IDS_TOOLONGPATH` with the new `ELB_PATHITEMS` - Find ignore list, archiver auto-configuration
  folders - else `IDS_TEXTTOOLONG`) and gives the focus back to the edit (whole text selected) when it
  is visible. The focus going to the dialog's Cancel button gives the edit up (nothing stored, nothing
  asked) - else Cancel could not be reached while a refused edit is open.

## Deviations

- T012 (Shell Extensions page submenu name): `src/dialogse.cpp` is one block comment at HEAD - the page
  is not built; nothing changed there.
- Not changed (scope): `SalGetWindowTextU8` keeps its cut for its other callers (each measures first or
  is listed by 251 as a leftover); the translator / tserver tools (built without `INSIDE_SALAMANDER`);
  plug-ins (`winliblt`).
- The owners' buffers stay `MAX_PATH` (fixed `EDTLB_DISPINFO::Buffer`, owners' fixed storage) - refused,
  not kept in a larger buffer (spec Clarifications).

## Checks

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- `.\build.cmd` -> `BUILD SUCCEEDED`, exit 0.
- `saltests.exe` -> `saltests: 657848 checks, 0 failed` (no new pure rule: `SalWTextFitsU8` reused).
- Probe `ft468_probe.ps1` (hidden desktop, ACP 1250):
  - before (HEAD0 build, `probe/result_before.txt`): PASS 12, FAIL 7 - `elb-cjk100-enter/-tab/-killfocus`
    stored 86 letters, nothing asked; `prefix-cjk34` accepted and stored 33 letters (99 bytes).
  - after (`probe/result_after.txt`): PASS 26, FAIL 0 - the three `elb-cjk100-*` rows: "The text is too
    long. Please shorten it.", the edit open with all 100 letters, the seeded name kept; `-retry`:
    shortened to 86 letters + Enter stored whole; `-cancel`: given up, nothing asked; 86 CJK and ASCII
    stored whole; `prefix-cjk34` refused, Configuration open, the field as typed; `prefix-cjk33` kept.
- Regression: 465 `wt_probe.ps1` (plain) PASS 34 / FAIL 0 (`probe/result_wt465_after.txt`); 251
  `dlg251_probe.ps1` PASS 42 / FAIL 0 (`probe/result_dlg251_after.txt`) after the fix below.

## Findings fixed on the way

- Severity 2 (probe drift): 251's `dlg251_probe.ps1` rows `vw-cmd` / `vw-ctl` opened Configuration
  page 19 - Icon Overlays since 312 (Tabs) and 454 (Tree View) inserted pages - and failed "list 584
  not found" (4 FAIL with this build; the program is not involved); `ed-cmd` (page 21) tested the
  Viewers page. Now Viewers 21, Editors 23: 42 / 0.

## Translations

None: no UI string, menu or dialog was added or changed (`IDS_TOOLONGPATH`, `IDS_TEXTTOOLONG` exist).
