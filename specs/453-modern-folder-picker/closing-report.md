# Closing report - 453-modern-folder-picker
Backlog item: modern-folder-picker - Browse for folder: old light tree dialog, garbled title; cut hint link
Outcome: closed

## What changed

- Every *Browse* for a folder - the core's `GetTargetDirectory` (Change Directory, Copy / Move
  target, Find's look-in, the drive menu's Network, the Drives settings page, hot paths, archive
  update, the user-menu directory) and the plug-ins' `SplBrowseForFolderU8` / the plug-in service
  `CSalamanderGeneral::GetTargetDirectory` (PictView, UnCAB, Undelete, FTP, automation) - shows the
  modern Windows folder picker (`IFileOpenDialog`, pick-folders, file-system only) through one
  shared header-only helper `src/common/salfolderpick.h` (`SalPickFolderW`).
- The title is passed wide: no more garbled Czech title. The caller's comment line is shown as a
  text line of the picker. The picker opens in the field's folder or its nearest existing parent;
  a result too long for the caller is refused (`IDS_TOOLONGPATH` / the plug-ins' message), never
  cut; NetHood folder shortcuts are followed as before (121, 286, 304).
- Any thread: no COM / implicit MTA -> OLE for the call; explicit MTA -> a helper STA thread while
  the caller dispatches; a child owner stands for its top-level window.
- The Change Directory dialog's "path hints" hyperlink is removed (control 457,
  `IDS_CHANGEDIR_HINT` 13556; the string bundle is kept); the 8 enabled languages refreshed.
- The manual (Change Directory, Copy, Move) names the standard Windows folder picker.
- Plug-in interface unchanged (comments only in `spl_gen.h`).

Both maintainer decisions are followed (the complete replacement by the modern picker; the hint
link removed entirely).

## Measurements (before / after, commands)

Probe `specs/453-modern-folder-picker/probe/mfp453_probe.ps1` on the hidden desktop
(`tools\run_on_hidden_desktop.ps1`, Debug build):
- before (`c9571a26`, `probe/result_before.txt`): 7 FAIL - the Czech title garbled
  (`ZmÄ›nit adresĂˇĹ™`), the old tree, control 457 present, a missing start folder not handled.
- after (`e2a0d55c`, `probe/result_after.txt`, label `after-review4`, a fresh fixture under
  `%TEMP%`): 8 RUN rows PASS (`cd-title-cs`, `cd-hint`, `cd-child` with the comment line shown,
  `cd-missing`, `cd-cancel`, `cd-long` refused whole, `find-browse` with the start folder kept,
  `drv-browse`), every END row PASS, registry restored identical.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- `.\build.cmd` -> BUILD SUCCEEDED (core and every plug-in); `.\build.cmd full` -> BUILD SUCCEEDED,
  198 language modules.
- saltests -> `289081 checks, 0 failed` (`TestFolderPick453` 50 checks, `TestFolderPickCom453`,
  `TestFolderPickShortcut453`); negative controls: 3, 2, 3 and 1 failed, each restored to 0.
- Translations (`salamand`): 0 gaps, 0 DeepL characters, 16 files / 32 deleted rows,
  `slt --verify` byte-exact.

## Reviews (findings and what was done)

Four independent refute-first rounds, none with a MUST finding (details in `fix-log.md`, *Review*):
1. SHOULD: the picker needed COM on the calling thread (Find's thread) -> `WithCom`; NOTE: a panel
   as owner -> `OwnerWindow`; the Find route added to the probe.
2. SHOULD: an explicit-MTA caller waited for ever -> helper STA thread; SHOULD: the comment line
   lost (Undelete's and UnCAB's only explanation) -> shown via `AddText`; SHOULD: the Find row
   proved only the look -> it checks the start folder.
3. No SHOULD; NOTEs fixed: `WM_QUIT` re-post checked, a failed wait keeps dispatching, the
   shortcut reading runs with COM.
4. SHOULD: the Find row set a selection Find never read -> the field gets the focus first; NOTE:
   the shortcut wrapping tested (`TestFolderPickShortcut453`, with a recorded limit: in saltests
   the "no COM" thread is in the implicit MTA).

## Owed to a person (the lines added to the release checklist)

Four lines added to `manual-checks-owed-before-the-next-release`: the real mouse in the Czech
picker; the dark look with Windows apps in Dark mode; Change Drive > Network without the Nethood
plug-in; the plug-ins' Browse buttons (PictView, UnCAB, Undelete, FTP).

Limit stated in the CHANGELOG: the picker follows the Windows app theme only, not the program's
own Dark theme - on the maintainer's machine (Windows apps light) it stays light.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

All review findings above (severity 1-5); FTP's UTF-8 start folder, which the old code-page
`BFFM_SETSELECTION` could not select, now selected (the forwarder's `SalLegacyToU8Alloc`).

## New Inbox items (slug - title)

None.
