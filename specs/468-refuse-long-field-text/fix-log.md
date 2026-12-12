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

## Review

### Review 1 (independent agent, refute-first, on 17c5ac78)

- MUST - a refused edit could be saved into another item: with the refused edit left open, a key sent to
  the list box (Down) or a page switch and back moved the selection, and the next Enter saved the edit's
  text into the newly selected item (`OnSaveEdit` used `GetCurSel`). Reproduced by the reviewer's probe
  (item 2 'second468' overwritten). Fixed: `EditIndex` (the item the edit was opened on) is the target
  of every save; while a refused edit is open the list box takes no `WM_KEYDOWN` / `WM_CHAR` and hands a
  `WM_SETFOCUS` to the edit. Probe rows `wrong-direct` and `wrong-pageswitch` (two seeded items, Down
  to the list box after the refusal, rename to 'renamed468', Enter): PASS - selection unchanged, item 1
  'renamed468', item 2 'second468'.
- SHOULD - the focus given back to the edit must not take the focus from another program: the refusal
  handler now returns the focus only when the dialog is the active window; a `WM_KILLFOCUS` to no window
  of the thread (another program took the focus) asks nothing and keeps the edit open with its text
  (asked the next time the user leaves it). Probe row `elb-cjk100-away`: PASS. The `killfocus` row now
  names Configuration's OK button as the window taking the focus (a click on OK): asked, kept.
- SHOULD - Find options: a saved option name longer than the edit's buffer is shown cut at a whole
  letter; handing the edit back unchanged stored the cut name. Fixed in `finddlg2.cpp`: the unchanged
  cut text keeps the whole name. Reading only - no probe row (the option list needs a seeded name of
  more than 259 bytes in a registry blob the probe does not write).
- SHOULD - tests: the new `Validate` checks had no rows. Added `cmd-args-cjk11000` (refused),
  `cmd-args-cjk10000` (stored whole) and `cmd-prog-cjk33000` (path message) on the Command Shell page.
  The Enter network password, Pack and Copy/Move More checks stay reading-only (each is one
  `DlgItemTextFitsU8` call of the kind 251's probe drives; their dialogs need a network share, a packer
  and a selection the probe does not build).
- SHOULD - the mouse capture released by the refusal handler (a real OK click under the message) and a
  real focus move / mouse page switch / Alt+Tab: not drivable on the hidden desktop (no real mouse or
  keyboard) - NOT DRIVEN, lines of the release checklist.
- NOTE - pressing Cancel and dragging off it gives the edit up (the typed text lost, nothing stored
  cut): accepted, the same as Escape. NOTE - the EditLine message's title is the program name
  (`MAINWINDOW_NAME`, as the winlib invalid-number message): accepted. NOTE - a heap overflow in the Find
  ignore list `strcpy` of a path longer than 259 bytes (pre-existing, severity 7): Inbox item
  `the-find-ignore-list-copies-a-path-longer-than-259-bytes` (`review:468`). NOTE - `BACKLOG.md` churn
  comes from the backlog tool.
- After the fixes: build `BUILD SUCCEEDED`; `saltests: 657848 checks, 0 failed`; encoding guard
  `TOTAL: 0`; `ft468_probe.ps1` PASS 43 / FAIL 0 (`probe/result_after.txt`); 465 `wt_probe.ps1` PASS 34
  / FAIL 0; 251 `dlg251_probe.ps1` PASS 42 / FAIL 0.

### Review 2 (independent agent, refute-first, on bcccca73)

- No MUST finding. Re-ran `ft468_probe.ps1` (PASS 43 / FAIL 0, registry identical); enumerated the 59
  core `EditLine(` sites: every window read is measured whole in `Validate` (or guarded in `Transfer`)
  with the size it is read with, so the refusal inside `EditLine` is a last guard no site reaches; the
  three review-1 fixes complete except the SHOULD below.
- SHOULD (severity 3) - `EditIndex` went stale when the owner changed the list under a refused edit
  (Alt+R Reset of the Find ignore list, Alt+A Add of Find options, Alt+F4 of the archiver
  auto-configuration with an edit open: the retry renamed another item, or an empty row's save
  allocated a path never freed). Fixed: `CEditListBox::OnItemsChanging` runs before `AddItem` /
  `InsertItem` / `SetItemData` / `DeleteItem` / `DeleteAllItems`; a change after the edit's item moves
  nothing; outside the edit's own save a change at or before it gives the edit up (nothing stored, the
  same as Cancel); inside the save (the owner adds the saved item) `EditIndex` follows the item. Probe row
  `wrong-submenu` (the Submenu check box clicked under a refused edit - the owner inserts the closing
  item after the edited one): PASS - item 1 'renamed468', item 2 the closing item, item 3 'second468' -
  a regression row only: the insertion is after the edited item, so it passes on bcccca73 too (review
  3). Both real branches (follow the item inside the save, give the edit up outside it) are reading
  only: the owners that change the list at or before the edited item (Find ignore list Reset, Find
  options Add, archiver auto-configuration closed by its X) are not on Configuration's pages the probe
  drives.
- NOTE - when `EditLine` refuses, the caller's buffer is left as it was (an uninitialised local stays
  unterminated): accepted - every current site checks first (review 2 enumerated them), and writing an
  empty value on a refusal is what CLAUDE.md (104) forbids; a new site must measure in `Validate`.
- NOTE - the person checks were not yet lines of the release checklist: done at closing (step 8).
- NOTE - a refusal posted by a keyboard mnemonic's focus change is shown inside the message loop of the
  question that button opens (Reset): accepted - the refusal comes first, the focus is not taken from
  the question (the active-window check), the answer decides as before.
- After the fix: build `BUILD SUCCEEDED`; `saltests: 657848 checks, 0 failed`; encoding guard
  `TOTAL: 0`; `ft468_probe.ps1` PASS 47 / FAIL 0 (`probe/result_after.txt`); 465 `wt_probe.ps1` PASS 34 /
  FAIL 0.

### Review 3 (independent agent, refute-first, on 74aa770c)

- MUST (severity 7) - the `CEditListBox` constructor called `DeleteAllItems()` before it set
  `EditLine` / `EditIndex` (and never set `SaveDisabled`); since 74aa770c `DeleteAllItems` reads them
  (`OnItemsChanging`), so a Release build could end a never-opened edit through a dangling pointer when a
  list box got the heap block of one freed under a refused edit (the Debug heap's `0xCD` fill hides it:
  `EditIndex` negative). Fixed: the edit's state (`EditLine`, `SaveDisabled` TRUE, `EditRefused`,
  `RefusalPosted`, `ShowingRefusal`, `EditIndex` -1) is set before `DeleteAllItems()`. Reading only (heap
  reuse is not drivable); every probe row constructs list boxes on this path.
- SHOULD (severity 3) - the `wrong-submenu` row does not test 74aa770c's branches: the fix-log claim
  above corrected (regression row; the branches reading only).
- NOTE (severity 1) - the comment on `SaveDisabled` in `OnItemsChanging` was inaccurate: corrected.
- Callers enumerated by the reviewer (28 sites + the constructor): inside a save every `SetItemData`
  leaves `EditIndex` on the saved row; outside a save an ordinary edit is closed by the focus change
  before the owner changes the list; the archiver auto-configuration closed by its X now gives an
  ordinary edit up instead of saving it into the emptied list (which leaked an allocation).
- After the fix: build `BUILD SUCCEEDED`; `saltests: 657848 checks, 0 failed`; encoding guard
  `TOTAL: 0`; `ft468_probe.ps1` PASS 47 / FAIL 0; 465 `wt_probe.ps1` PASS 34 / FAIL 0.

### Review 4 (independent agent, refute-first, on 033cced7)

- No MUST. The constructor order checked (every member the list box's `WindowProc` and
  `OnItemsChanging` read is set before `DeleteAllItems`); all 11 `CEditListBox` constructions and their
  owners' `EDTLBN_GETDISPINFO` handlers, the list-change callers and the `EditLine(char*)` sites
  re-enumerated. Re-ran: build up to date, saltests 657848 / 0, encoding guard `TOTAL: 0`,
  `ft468_probe.ps1` PASS 47 / FAIL 0 on HEAD; **negative control**: `main`'s (992298da) program built in a
  worktree, the same probe PASS 24 / FAIL 19 (the `elb-cjk100-*` rows store 86 letters, `prefix-cjk34`
  33 letters, `cmd-args-cjk11000` cut to 32769 bytes, `cmd-prog-cjk33000` to 98301 bytes, the `wrong-*`
  rows fail because nothing is refused).
- Only findings of severity 1-2 - by the maintainer's rule (a round with nothing above 3: no more
  fixing, Inbox, close):
  - SHOULD (severity 2, pre-existing) - the archiver auto-configuration folder list shows a 259-byte path
    cut by bytes (`packac.cpp`, `strncpy_s(..., BufferLen, ..., _TRUNCATE)`) and stores it cut when it is
    handed back unchanged: Inbox item
    `the-archiver-auto-configuration-folder-list-shows-a-259-byte` (`review:468`).
  - NOTE (severity 2) - a mnemonic push button that closes the dialog completes before the posted
    refusal: the typed text is dropped, nothing is stored cut - accepted by the spec (a closing dialog).
  - NOTE (severity 1) - no row at the exact 259 / 260-byte boundary: the measure is `SalWTextFitsU8`,
    covered by saltests - accepted.

## Translations

None: no UI string, menu or dialog was added or changed (`IDS_TOOLONGPATH`, `IDS_TEXTTOOLONG` exist).
