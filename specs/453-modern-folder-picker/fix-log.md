# Fix log - 453-modern-folder-picker

Backlog item `modern-folder-picker` (created 2026-12-05 at the maintainer's request, run by
`/tandem-backlog-implement`). `HEAD0` = `c9571a26`.

## Maintainer decisions (binding, item `## Decisions`)

1. Replace the folder picker completely with the modern standard Windows folder picker.
2. Remove the clickable "path hints" hyperlink of the Change Directory dialog entirely.

Both bind what is built; neither is about the procedure.

## Measurement before (step 3)

Probe `probe/mfp453_probe.ps1` (written for this feature), Debug build of `c9571a26`, hidden
desktop, fixture under `build\tc453_mfp` (the old tree hides `%TEMP%` - feature 286's trap):

```text
powershell -File tools\run_on_hidden_desktop.ps1 -Log <scratch>\result_before.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File <scratch>\mfp453_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Lib ...\fix_probe_lib.ps1 -FixtureBase D:\Projects\tandemcommander\build -Label before"
```

Result `probe/result_before.txt`: 7 FAIL.
- `cd-title-cs`: caption `Změnit adresář`, picker title `ZmÄ›nit adresĂˇĹ™` (UTF-8 bytes shown in
  code page 1250 - `SetWindowText` of `DirectoryBrowse`, `shellib.cpp`), modern False.
- `cd-hint`: control 457 present ("path hints").
- `cd-child`, `cd-long`: the old picker, no folder field.
- `cd-missing`: start folder gone -> OK left the field at the missing path.
- `cd-cancel`, `drv-browse`: correct result, but modern False.

Probe trap: the folder button's menu is the program's own popup (`PopupMenuClass`, not
`#32768`); the probe opens it with `WM_USER_BUTTON` (WM_APP + 244, lParam 1 = first item
selected) and posts Enter.

Environment: `AppsUseLightTheme = 1` (Windows apps light), `SystemUsesLightTheme = 0`. The
program's Dark theme is its own setting (`IsDarkThemeActive`); the modern picker follows the
Windows app theme only (research R4).

## Analyze

Pass 1: C1 MEDIUM (T012 did not name the helper's network switch) fixed; D1 LOW accepted - the
constitution's principle II ("user-facing behaviour changes opt-in") read as in the tree's
practice: the function (a folder is picked, the same result) is unchanged, only the dialog's
look, by the maintainer's binding decision. Pass 2: no CRITICAL / HIGH.

## Implementation

- `src/common/salfolderpick.h` (new, header-only): `SalFolderPickStartW` / `SalFolderPickParentW`
  (pure: which folder the picker opens in), `SalFolderPickDetail::StartItem` (the first existing
  folder among the start text and its parents; stops at a missing server / share / empty drive),
  `SalPickFolderW` (`IFileOpenDialog`, `FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM |
  FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR`, `SetTitle`, `SetFolder`, Network by its known-folder id
  spelled out - no GUID library needed; `__uuidof(FileOpenDialog)`).
- `src/shellib.cpp`: `DirectoryBrowse`, `CBrowseData` and `SalSHGetPathFromIDListU8` removed;
  `GetTargetDirectoryAux` converts the UTF-8 title / start folder, calls the picker through
  `PickFolderGuarded` (`__try` kept there - `TRACE_E` in the caller needs unwinding, C2712),
  converts the result whole into `MAX_PATH` bytes or sets `tooLong` (286 unchanged:
  `ResolveNetHoodPath`, `IDS_TOOLONGPATH`, `path` written only on success).
- Core callers: titles (and the unused comments) `LoadStr` -> `LoadStrU8` in `dialogs2.cpp`,
  `dialogs5.cpp`, `execute.cpp`, `fileswn0.cpp`, `fileswn3.cpp`, `finddlg1.cpp`, `salamdr3.cpp`
  (2), `toolbar6.cpp`. The Change Directory route already passed its caption as UTF-8 - the
  garbled title is gone because the picker now takes the title wide.
- `src/zip.cpp` `CSalamanderGeneral::GetTargetDirectory`: the plug-in's title and start folder
  through `SalLegacyToU8Alloc` (code page or UTF-8 - FTP passes a UTF-8 folder, which the old
  code-page `BFFM_SETSELECTION` could not select); the result still goes back in the code page
  (069).
- `src/plugins/shared/splfiledlg.h`: `SplBrowseForFolderU8` on `SalPickFolderW`; the old callback
  (`CBrowseData`, `BrowseCallback`) removed; NetHood (121) and the whole-target refusal (304)
  unchanged. `spl_gen.h`: comment only (no ABI change).
- Change Directory: the `CHyperLink` (dialogs3.cpp), the `RTEXT` 457 (`lang.rc`, `lang.rh`) and
  `IDS_CHANGEDIR_HINT` 13556 (`texts.rc2`, `texts.rh2`) removed; the string bundle 13552-13567
  keeps its other strings (rule 084).
- Manual: `dlgboxes_chdir.htm`, `dlgboxes_copy.htm`, `dlgboxes_move.htm` say "the standard Windows
  folder picker" instead of "the Browse dialog box".

Traps met:
- Bash here-documents collapsed the doubled backslashes of the first saltests block (rule 123):
  the block was rewritten with the editor and spliced by a script file.
- In the pick-folders form the picker's folder field is `Edit` id 1152 right in the dialog (not
  the file form's name box 1148) - the probe looks for it first.

## Tests

- saltests `TestFolderPick453`: 50 checks (normalization, refusals, buffer whole-or-refused, the
  parent walk, and the walk on real folders under `%TEMP%`: a missing folder and a path inside a
  file both open the nearest existing folder; an `ftp://` / relative / empty text gives no item).
  Whole run: `saltests: 289061 checks, 0 failed`.
- Negative control (T004): the "X:name" refusal disabled and the parent walk switched off ->
  `saltests: 289061 checks, 3 failed` (`Start453(L"C:doc", NULL)`, the missing-folder walk, the
  archive-path walk); header restored, 0 failed.
- Probe after (`probe/result_after.txt`, Debug build of the feature): 7 RUN rows PASS (before 7
  FAIL): `cd-title-cs` the picker titled `Změnit adresář` like the dialog, modern; `cd-hint` no
  control 457; `cd-child` a 20-CJK-letter child typed and picked whole (107 bytes); `cd-missing`
  opens and returns the nearest existing parent; `cd-cancel` field unchanged; `cd-long` a
  317-byte child refused with "The path specified is too long.", field unchanged; `drv-browse`
  modern, returns the initial folder. Every END row PASS (exit 0, no stray window, no report);
  registry restored identical.
- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- `.\build.cmd` and `.\build.cmd full` -> BUILD SUCCEEDED (198 language modules).

## Translations (stop-rules §2.13)

- Step 0 (`git diff $(git merge-base main HEAD) -- src/lang src/texts.rh2`): removed only -
  `DIALOG IDD_CHANGEDIR` control 457, `STRINGTABLE` 13556. No new or changed entries.
- Export: `src\vcxproj\build_langs.cmd --export-templates --module salamand` -> 1/1.
- Dry run (`--formality prefer_more`): 0 unique gaps, ~0 chars in all 8 languages (expected:
  nothing to translate).
- Merge `--budget 2000`: DeepL characters 0, validation failures 0. `git diff -- translations`:
  16 files, 32 deletions - per language the `.slt` rows `457,...` and `13556,...` and their two
  `.origin` keys; no layout drift, no other row.
- No pins needed (nothing new). `python -m translate.slt --verify` -> 306 files, round-trip
  byte-exact.

## Owed to a person (release checklist)

- Real mouse: Czech UI, Shift+F7 > folder button > *Procházet*: the standard Windows picker titled
  "Změnit adresář" in the field's folder; click a folder in the navigation pane, *Vybrat
  složku*: the field holds it.
- Windows apps in Dark mode: the picker is dark (it follows the Windows app theme only).
- Change Drive > Network (menu or drive bar): the picker opens at Network; picking a share opens
  it in the panel.
- PictView / Undelete / UnCAB / FTP *Browse*: the same modern picker; a folder with Czech letters
  comes back right.

## Review

Round 1 (refute-first, independent agent, HEAD `f68b768d`): no MUST. It re-ran `cd-title-cs`,
`cd-missing`, `drv-browse` (PASS), built the merge base `c9571a26` in a worktree of its own
(`cd-hint` FAILs there: control 457 present), saltests 289,061 / 0, encoding guard 0,
`check_portable_regsites.py` OK; both maintainer decisions followed; no data-loss route; callers
enumerated (9 core `GetTargetDirectory` calls; automation, demoplug, FTP, PictView, UnCAB,
Undelete). Its Find route row (scratch copy of the probe): the old build opened the old tree, the
new build the modern picker on the Find thread, the Find window answering, the folder written.

- SHOULD 1 (severity 4): `SalPickFolderW` relied on COM being initialised on the calling thread;
  without it `CoCreateInstance` answers `CO_E_NOTINITIALIZED` and Browse silently does nothing (the
  Find dialog's thread never initialises COM itself - in practice something did). Fixed:
  `SalFolderPickDetail::WithCom` initialises COM apartment-threaded for the one call when (and only
  when) the first attempt answers `CO_E_NOTINITIALIZED`, and releases it after; a thread with COM
  is left as it is. Test `TestFolderPickCom453` (a fresh thread: plain creation
  `CO_E_NOTINITIALIZED`, through `WithCom` S_OK after two calls, after it `CO_E_NOTINITIALIZED`
  again; a thread with its own COM keeps it). The review's `find-browse` row is now part of the
  probe.
- NOTE 4 (severity 3): the Change Drive network routes pass the panel (a child window) as the
  owner. Fixed on the way: `SalFolderPickDetail::OwnerWindow` replaces a child owner by its
  top-level window, so the whole program window is modal to the picker; tested (top-level and NULL
  stay, a child gives its top-level window).
- Negative control of both: `WithCom` without the retry and `OwnerWindow` without the replacement
  -> `saltests: 289070 checks, 2 failed` (`r.Wrapped == S_OK && r.Calls == 2`,
  `OwnerWindow(child) == top`); restored -> 0 failed.
- NOTE 1: the disabled languages (zh-CN, ru, uk) keep the two removed rows - accepted: the
  refresh covers the enabled languages only and those files were last touched by 046 (the tree's
  practice; they are not built).
- NOTE 2: CHANGELOG / FEATURE-HISTORY - written at closing.
- NOTE 3: the network-only route (no Nethood plug-in) is not driven by a probe - owed to a person
  (listed above).
- NOTE 5: the picker writes Windows' own common-dialog history (as the Open dialogs already do);
  `PRIVACY.md` unchanged - its claims are about the program's own keys.

After the fixes: build SUCCEEDED; saltests `289070 checks, 0 failed`; encoding guard 0; probe
`result_after.txt` (label `after-review1`): 8 RUN rows PASS (`find-browse` new: picker on the Find
thread, Find answers while it is open), every END row PASS, registry restored identical.

Round 2 (refute-first, independent agent, HEAD `fa5c4ce6`, scratch `%TEMP%\rev453b`): no MUST.
saltests 289,070 / 0; probe 16 PASS (fixture under `%LOCALAPPDATA%\Temp`); a re-run with a
visible fixture NOT RUN (the maintainer had started the installed program). Decisions followed;
no data-loss route (the shared start / result buffer is safe: the inputs are converted first);
callers enumerated again (9 core; automation, demoplug, FTP, PictView, UnCAB, Undelete 3x).

- SHOULD 1 (severity 5): on a thread of the multithreaded apartment `CoCreateInstance` succeeds,
  the apartment-threaded picker is created on a COM host thread and `Show(owner)` waits for ever
  on the caller's owner window (reviewer's `mta.exe 1 0`: hung > 25 s; the old
  `SHBrowseForFolderW` worked there). No caller in the tree browses from an MTA, but
  `spl_gen.h` lets plug-ins call from any thread. Fixed: `WithCom` decides by
  `CoGetApartmentType` - no COM or the implicit MTA: `OleInitialize` on this thread for the one
  call (OLE, not only COM - review 2's NOTE on drag and drop / clipboard in the picker's view);
  an explicit MTA: the call runs on a helper thread with its own STA while the caller dispatches
  its messages (`MsgWaitForMultipleObjectsEx`, a `WM_QUIT` met is posted again); an STA: as it is.
  `TestFolderPickCom453` rewritten: no COM (one call, saw an STA, released after), own STA (same
  thread, kept), explicit MTA (the call on another thread in an STA, a message sent to the
  waiting caller's window dispatched during the call, the caller still MTA after), implicit MTA
  (same thread, STA during the call, implicit MTA again after).
- SHOULD 2 (severity 4): the comment line was dropped - for Undelete (`fs2.cpp`, the temporary
  folder must be on another disk; the picker is asked again in a loop) and UnCAB (which cabinet
  is wanted) it is the only explanation. Fixed: `SalPickFolderW` takes the comment and shows it
  as a text line (`IFileDialogCustomize::AddText`); `GetTargetDirectory` (UTF-8, display fallback
  like the title), the plug-in forwarder (`SalLegacyToU8Alloc`) and `SplBrowseForFolderU8` pass it.
  Spec (clarification revised, FR-007), research, plan and contract updated. Probe `cd-child`
  checks the comment "Select the target directory." in the picker: `shown: window` (the previous
  build had no route for it: `(void)commentW` / not passed).
- SHOULD 3 (severity 3): `find-browse` passed on "modern" alone; in the reviewer's runs the
  look-in text was replaced by `Documents`. Cause: Find opens the picker in the SELECTED part of
  the look-in field (its rule since the old dialog, `finddlg1.cpp`, unchanged by 453): nothing
  selected = Windows' default folder, and the picked folder replaces the selection. The row now
  selects the whole text (`CB_SETEDITSEL`) and requires the field unchanged after *Select Folder*
  with nothing typed, and the Find window answering: PASS, `start folder kept: True`.
- NOTE (COM after an exception): an exception inside the shell skips the `OleUninitialize` of
  `WithCom` (the core catches it in `PickFolderGuarded`) - accepted, the thread's state after an
  exception in the shell is unknown anyway.
- NOTE (network only): the user may leave Network and pick a local folder - by the spec.
- NOTE (`splfiledlg.h` includes `../../common/salfolderpick.h`) - accepted, precedent
  `mhandles.cpp`; the header is header-only by the standing rule.
- Negative control: `WithCom` switched to "run as it is" -> `saltests: 289075 checks, 3 failed`
  (no COM, explicit MTA, implicit MTA rows); restored -> 0 failed.

After the fixes: build SUCCEEDED (core and every plug-in); saltests `289075 checks, 0 failed`;
encoding guard 0; probe `result_after.txt` (label `after-review2`): 8 RUN rows PASS (`cd-child`
with the comment shown, `find-browse` with the start folder kept), every END row PASS, registry
restored identical.

Round 3 (refute-first, independent agent, HEAD `34fb0e1a`, scratch `%TEMP%\rev453c`): no MUST, no
SHOULD. It drove the real picker from a test program on every COM state (explicit MTA with the
owner on the waiting thread: the picker on another thread, the owner disabled and enabled again,
the comment shown, S_OK, a `WM_QUIT` posted again with its code, the caller still MTA; the owner
of another thread; folder shortcuts on threads with no COM / STA / MTA: the target returned; a
188-character comment wraps, not clipped; Find's own `OleInitialize` still S_OK after the
picker). Negative controls of `TestFolderPickCom453` in a copy: no dispatching -> `MtaPumped`
fails; no `OleUninitialize` -> 4 fail; no `WM_QUIT` re-post -> 0 fail (NOTE 1). Probe NOT RUN
there (the installed program was running).

- NOTE 1 (severity 2): the re-posted `WM_QUIT` had no check. Fixed: the MTA call posts `WM_QUIT`
  (code 7) to the waiting caller; `CHECK(r.MtaQuitKept)`. Negative control (re-post switched
  off) -> `saltests: 289076 checks, 1 failed` (`r.MtaQuitKept`); restored -> 0.
- NOTE 3 (severity 1): a failed `MsgWaitForMultipleObjectsEx` fell through to a wait without
  dispatching. Fixed: it polls the thread (50 ms) and dispatches in between.
- NOTE 4 (severity 2): the folder-shortcut reading (`ResolveNetHoodPath` in the core,
  `ResolveNetHoodFolderW` in `SplBrowseForFolderU8`) needs COM and ran after `WithCom` had
  released it (measured by the reviewer: NULL on a thread without COM). Fixed: both run through
  `WithCom` as well (the wrapper itself is what `TestFolderPickCom453` proves; no path where the
  picker itself returned a shortcut appeared).
- NOTE 2 (severity 2): on the explicit-MTA route a crash inside the shell happens on the helper
  thread, outside the core's `__try` (`PickFolderGuarded`) - accepted: no caller in the tree
  browses from an MTA; a crash there reaches the program's crash handler, as any other thread's.

After the fixes: build SUCCEEDED; saltests `289076 checks, 0 failed`; encoding guard 0; probe
`result_after.txt` (label `after-review3`): 8 RUN rows PASS, every END row PASS, registry restored
identical.

Round 4 (refute-first, independent agent, HEAD `40a10ac0`, scratch `%TEMP%\rev453d`): no MUST.
The seven original rows PASS with a fixture path never used before; both decisions followed; no
data-loss route; callers enumerated again. 40a10ac0 checked with a test program building a real
folder shortcut with a Czech target: through `WithCom` the target is returned on every COM state
(no COM - where the direct reading fails -, explicit MTA, STA, implicit MTA, which is restored
after); the `[&]` captures outlive the helper thread; the polling fallback ends.

- SHOULD 1 (severity 3): `find-browse` FAILed 4 of 4 there (`look-in after: ...\Documents`):
  Find reads the selection it STORED when the field lost the focus (`CComboboxEdit::GetSel`,
  `execute.cpp`), and the probe's `CB_SETEDITSEL` went to a field without the focus. The program
  is right (a click on the button takes the focus and stores the selection); the PASS of the
  earlier runs came from Windows' per-program memory of the last folder (not proven). Fixed: the
  row gives the field the focus first (`WM_NEXTDLGCTL`), then selects the whole text. Re-run with a
  fixture never used before (`%TEMP%\tc453fresh`): PASS, `start folder kept: True` - where the
  reviewer's runs without that step failed (the negative control).
- NOTE 1 (severity 2): no check covered the `WithCom` wrapping of the shortcut reading. Added
  `TestFolderPickShortcut453`: a folder shortcut (feature 286's fixture helpers) with a Czech
  target, read on a new thread through `WithCom` -> the target whole. Its premise (the direct
  reading fails without COM) holds only on a thread with no COM at all; in the saltests process
  that thread is in the implicit MTA (some test or library holds an MTA), so the premise check is
  conditional (`NoCom`) and the wrapper's removal is not caught here - the reviewer's program
  measured it (direct NULL / through `WithCom` the target). Recorded as a limit of the test.
- NOTE 2 (severity 1): a failed `WithCom` (OLE or thread creation) leaves the shortcut unresolved,
  as before 40a10ac0 - accepted: the picker's own `WithCom` call has just succeeded on that thread.

After the fixes (only the test and the probe changed; no product code): build SUCCEEDED;
saltests `289081 checks, 0 failed`; encoding guard 0; probe `result_after.txt` (label
`after-review4`, fixture `%TEMP%\tc453fresh`): 8 RUN rows PASS, every END row PASS, registry
restored identical.
