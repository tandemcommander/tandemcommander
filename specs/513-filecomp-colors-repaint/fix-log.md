# Fix log - 513 File Comparator's Colors settings page in Dark

Backlog item `file-comparator-settings-the-colors-page-blocks-a-repaint-in` (source measure:511).
HEAD0 `b3ce291a`.

## Measurement before (b3ce291a, Debug x64 build of HEAD0)

Probe `probe/fccolors_probe.ps1` (first version), label `before`, hidden desktop:

```text
powershell -File tools\run_on_hidden_desktop.ps1 -WaitSeconds 900 -Log %TEMP%\tcfcprobe\result_before.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File %TEMP%\tcfcprobe\fccolors_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Repo . -OutDir %TEMP%\tcfcprobe -Label before"
```

Result (`probe/result_before.txt`):

- DARK page 0: idle CPU 0 ms / 3 s, repaint 8 ms.
- DARK page 1 (Colors): idle CPU 0 ms, the synchronous repaint did not return in 15 s, CPU 0 ms
  meanwhile; afterwards WM_NULL to the main window timed out, Change Directory did not open.
- DEFAULT pages 0-2: repaint 9 / 11 / 12 ms, program alive.

The main thread's stack (cdb `-pv`, local PDBs only; `probe/stack_before_DARK1.txt`):
`CCallStack::HandleException` (waiting) ← `TopLevelExceptionFilter` ← `KiUserExceptionDispatcher` ←
`filecomp!CPropPageColors::ItemChanged` (dialogs2.cpp:128) ← `UpdateColors` (174) ← `DialogProc`
(374, the `WM_SYSCOLORCHANGE` case) ← `CPropSheetPage::CPropSheetPageProc` (winliblt.cpp:1012,
default branch) ← COMCTL32 (a button) ← `UxTheme!SetWindowTheme` ← `ThemeApplyChildEnumProc`
(themes.cpp) ← `ThemeApplyToDialog` ← `CPropSheetPageProc` (winliblt.cpp:966, `WM_INITDIALOG`,
before the page's own handler) ← `CreateDialogIndirectParam` (the page being created on
`PSM_SETCURSEL`).

The crash report of that run (`%LOCALAPPDATA%\Tandem Commander\TC0.6.1X64-20261217-233527.TXT`,
excerpt in `probe/crash_before_excerpt.txt`): `access violation: read on 0x0000001BFFFFFFFF`,
call-stack messages `CPropPageColors::DialogProc(0x4E, 0x6F, ...)` → `UpdateColors(-1)` →
`ItemChanged(-1)`: `WM_NOTIFY` from control 0x6F = 111 = `IDB_LINENUM1` (a colour push button
themed `DarkMode_Explorer`). 33 crash reports of 2026-12-17 in that folder carry the same
`ItemChanged(-1)` stack - every Dark run of the 511/512 probes crashed the program here.

**Conclusion**: not a paint that never finishes but a crash while the Colors page is created in
Dark. `CPropPageColors::DialogProc`'s `WM_NOTIFY` case breaks only for `PSN_SETACTIVE`; every other
notification falls through into `WM_SYSCOLORCHANGE` → `UpdateColors(CB_GETCURSEL)`; before the
page's `WM_INITDIALOG` the item list is empty (`CB_ERR` = -1) and `Preview1` / `Preview2` are
uninitialised. Default: `ThemeApplyToDialog` is a strict no-op, no early notification. Reachable:
a Dark user opens File Comparator's configuration and clicks the Colors tab.
The 511 note "the program still answered messages" was wrong: the main thread sat in the crash
handler.

## Decisions

- Fix inside File Comparator (spec Clarifications): `break` for all `WM_NOTIFY` codes; NULL-init
  and guards for the parts that do not exist before `WM_INITDIALOG` and for an index outside the
  table. The shared order in winliblt (theming before the page's init, feature 036) is unchanged.

## The probe (T002)

`probe/fccolors_probe.ps1` extended: whole-window captures (PrintWindow `PW_RENDERFULLCONTENT`,
retaken after a repaint when the page area is blank - the first `before2` attempt with
`PW_CLIENTONLY | PW_RENDERFULLCONTENT` returned a blank Colors page in Default, a capture
artefact, so that run was discarded and repeated), 7 timed repaints per page (median), a control
inventory per page and theme, the item list walked, `WM_SYSCOLORCHANGE`, *Restore Defaults*, new
crash reports (an excerpt kept, the full report moved to `%TEMP%\tc513_reports`), Default page
captures and repaint medians compared with the `-BeforeLabel` run. The sheet is always cancelled.

## Before (T003) - `before2`, unchanged build of b3ce291a

`probe/result_before2_rows.txt`: DARK page 0 PASS (median 7.7 ms); DARK page 1: the first repaint
did not return in 15 s, `FC-ALIVE` FAIL, `FC-CRASH` FAIL (1 new report: the same
`ItemChanged(-1)` access violation, `probe/crash_before2_DARK_excerpt.txt`, stack
`probe/stack_before2_DARK1.txt`). DEFAULT: every row PASS; medians 8.7 / 11.0 / 12.4 ms; the Colors
page: 3 items, descriptions 2 / 4 / 4, previews 169 / 160 colours. 3 FAIL rows - the negative
control: the probe fails on the defect.

## Fix (T004, T005) - `src/plugins/filecomp/dialogs2.cpp`

- `WM_NOTIFY`: `break` for every code (the `PSN_SETACTIVE` font setting kept, only when the
  previews exist). No notification runs the colour refresh any more.
- Constructor: `ColorButtons`, `Preview1`, `Preview2` start as NULL.
- `ItemChanged`: returns for an index outside `0..CD_NUMBER_OF_ITEMS-1` or before the buttons are
  attached; skips a row whose button was not attached.
- `UpdateColors`, `WM_QUERYNEWPALETTE`, `WM_PALETTECHANGED`: a NULL preview is skipped.
- The colour button commands (`IDB_LINENUM*`, `IDB_TEXT*`): return when no item is selected.

## After (T006-T008) - `after`, fixed build

`probe/result_after_rows.txt`: **0 FAIL**.

| Row | Dark | Default |
|---|---|---|
| FC-REPAINT 0 / 1 / 2 (median ms) | 8.0 / 6.4 / 10.8 | 8.8 / 7.0 / 12.2 |
| FC-SPEED (bound max(x1.2, +5 ms)) | PASS (page 0 vs before2 7.7; 1, 2 vs Default) | PASS (vs 8.7 / 11.0 / 12.4) |
| FC-CONTENT-1 | 3 items, descriptions 107,108, buttons 111,115,116, previews 193 / 181 colours | same, previews 169 / 160 |
| FC-ITEMS | 2 / 4 / 4 descriptions, buttons per item as Default | same |
| FC-SYSCOLOR, FC-DEFAULTBTN | PASS (6.3 / 6.7 ms) | PASS (7.0 / 7.0 ms) |
| FC-ALIVE, FC-CRASH | PASS, 0 new reports | PASS, 0 |
| FC-SAME 0 / 1 / 2 (page area vs before2) | - | 0 / 0 / 0 pixels differ |
| FC-INV-SAME 0 / 1 / 2, FC-ITEMS-SAME | PASS | |

The Colors page in Default repaints faster (median 11.0 -> 7.0 ms): before the fix every
notification of a themed button (its custom draw on each paint) re-ran the colour refresh, which
repainted both previews synchronously. The Dark capture `probe/captures_after/page1_DARK.png`
shows the whole page (list, two colour buttons, both previews, Restore Defaults).

The item's measurement repeated: a synchronous repaint of the sheet on the Colors page and on the
page after it returns in Dark (6.4 / 10.8 ms) as in Default; the program answers and opens Change
Directory afterwards.

## Checks

- Encoding guard: `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- Build: `.\build.cmd` -> `BUILD SUCCEEDED`.
- saltests (no core or `src/common` change, run anyway): `saltests: 661248 checks, 0 failed`.
- Translations: no UI string, menu or dialog changed - no `.slt` refresh.

## Checked on the way

- Other plug-in pages with the same pattern (`case WM_NOTIFY:` whose `PSN_SETACTIVE` branch breaks
  inside the `if`): `grep -rn -A8 "case WM_NOTIFY:" src/plugins` - only File Comparator's Colors page.
- The crash reports of 2026-12-17 in `%LOCALAPPDATA%\Tandem Commander`: 32 more with this
  defect's `ItemChanged(-1)` stack (the 511/512 probe runs), and 5 of another crash (Database
  Viewer's menu bar, `CMenuBar::DrawItem(0xDDDDDDDD)` while the program closed) - severity 7, an
  Inbox item: `db-viewer-a-click-on-its-menu-bar-while-the-program-closes` (measure:513).
- The item's severity 6 understated the defect: it is a crash in a common scenario in Dark (a user
  opening File Comparator's Colors settings) - recorded here; the item closes with this feature.

## Review

Round 1 (independent refute-first agent, branch HEAD 86fc343a): **no MUST**.

- Re-measured: probe label `review1` (fixed build) 0 FAIL; Dark medians 7.8 / 6.4 / 11.0 ms,
  Default 8.6 / 6.8 / 12.4 ms; Default page captures pixel-identical to `before2`; the Dark Colors
  capture inspected - every control and both previews present.
- Own negative control: `main` (b3ce291a) File Comparator built alone into a scratch build folder
  and dropped into a copy of the build tree, label `review1neg`, Dark: 3 FAIL (repaint, alive,
  crash; the same `0x0000001BFFFFFFFF` access violation) - the plug-in change alone removes the
  defect. The reviewer deleted its own probe files; `git status` clean afterwards.
- Callers enumerated (ItemChanged, UpdateColors, the preview calls); every path that needs the
  colour refresh calls `UpdateColors` directly; `PSN_KILLACTIVE` / `PSN_APPLY` / `Transfer` still
  reach the base class as before; no change to what is stored.
- SHOULD 1: the trap is shared - in Dark every plug-in dialog / property page built on winliblt
  (`CDialogProc`, `CPropSheetPageProc`) gets `WM_NOTIFY` from its themed push buttons before its own
  `WM_INITDIALOG`. The reviewer's scan of the plug-ins' `case WM_NOTIFY:` handlers found none other
  that uses state set up in `WM_INITDIALOG` (each filters on code, id or a NULL check first).
  Done: the FEATURE-HISTORY entry states the trap, and `CLAUDE.md` gets one standing-rule line.
- NOTE 1 (ItemChanged gives up for the whole item if row 0's button failed to attach): accepted -
  attaching is not expected to fail; before the fix it was a NULL dereference.
- NOTE 2 (FR-006 "refresh after a colour is picked" not driven - the popup menu and the Choose
  Color dialog): the path is unchanged and calls `UpdateColors` directly; a line of the release
  checklist (`manual-checks-owed-before-the-next-release`) asks a person to pick a colour in Dark.
- NOTE 3 (the break and the guards each prevent the crash): kept as defence in depth.
- NOTE 4 (FEATURE-HISTORY / CHANGELOG): written at closing.
- NOTE 5 (the probe moves its own crash reports to `%TEMP%\tc513_reports`): by design.
