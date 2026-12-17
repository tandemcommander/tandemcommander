# Closing report - 513-filecomp-colors-repaint
Backlog item: file-comparator-settings-the-colors-page-blocks-a-repaint-in - File Comparator settings: the Colors page blocks a repaint in Dark
Outcome: closed

## What changed

- The item's "blocked repaint" was a crash: in Dark, creating File Comparator's *Colors* settings
  page crashed the whole program. winliblt themes a page's controls before the page's own
  `WM_INITDIALOG`; a themed colour push button sent `WM_NOTIFY`; `CPropPageColors::DialogProc` let
  every notification except `PSN_SETACTIVE` fall through into `WM_SYSCOLORCHANGE` →
  `UpdateColors(-1)` → `ItemChanged(-1)` → `ColorItems[-1]` (access violation).
- `src/plugins/filecomp/dialogs2.cpp`: `break` for every `WM_NOTIFY`; `ColorButtons`, `Preview1`,
  `Preview2` NULL from the constructor and checked; `ItemChanged` and the colour-button commands
  refuse an index outside the item table. The shared winliblt order is unchanged.
- `CLAUDE.md`: one standing-rule line (the shared trap: messages before `WM_INITDIALOG` in Dark).
- Probe `probe/fccolors_probe.ps1` (new).

CHANGELOG entry (the tree has no `## [Unreleased]` section - 0.6.1 is prepared and not published;
the maintainer adds it where the release puts it):

```text
- **Opening File Comparator's Colors settings in the Dark theme crashed the program** (feature 513):
  clicking the *Colors* tab of File Comparator's configuration in Dark ended the program with a
  crash report. The page now opens and works in Dark as in Default. In Default nothing changes,
  except that the page repaints a little faster.
```

## Measurements (before / after, commands)

`powershell -File tools\run_on_hidden_desktop.ps1 -WaitSeconds 1200 -Log specs\513-filecomp-colors-repaint\probe\result_<label>.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\513-filecomp-colors-repaint\probe\fccolors_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Repo . -Label <label> [-BeforeLabel before2]"`

- `before` (first probe version, HEAD0 b3ce291a) and `before2`: Dark page 1 (Colors) - the
  repaint did not return in 15 s, the program dead (`FC-ALIVE`, `FC-CRASH` FAIL, cdb stack and
  crash report excerpt in `probe/`); Default all PASS, medians 8.7 / 11.0 / 12.4 ms.
- `after`: 0 FAIL. Dark medians 8.0 / 6.4 / 10.8 ms, Default 8.8 / 7.0 / 12.2 ms; Default page
  captures 0 / 0 / 0 pixels different from before2; control inventories equal in both themes; the
  item list 2 / 4 / 4 descriptions; `WM_SYSCOLORCHANGE` and *Restore Defaults* repaint in ~7 ms;
  no crash report; the program answers and opens Change Directory afterwards.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` → `TOTAL: 0 finding(s)`.
- `.\build.cmd` → `BUILD SUCCEEDED`.
- `saltests.exe` → `saltests: 661248 checks, 0 failed`.
- Probe `after` 0 FAIL; reviewer's `review1` 0 FAIL; reviewer's negative control (old plug-in)
  3 FAIL.
- No UI strings changed - no `.slt` refresh.

## Reviews (findings and what was done)

Round 1: no MUST. SHOULD 1 (the trap is shared across winliblt pages) → FEATURE-HISTORY entry and
a `CLAUDE.md` standing rule; the reviewer's scan found no other plug-in page using unready state.
NOTE 2 (colour picking not driven) → release-checklist line. Other NOTEs accepted (fix-log *Review*).

## Owed to a person (the lines added to the release checklist)

- 1 check added to `manual-checks-owed-before-the-next-release`: in Dark, open File Comparator >
  Configuration > Colors, pick a colour through a colour button and press Restore Defaults - the
  swatch and previews update, no crash.
- Add the CHANGELOG entry above (no `## [Unreleased]` section in the tree).

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- The same fall-through re-ran the colour refresh (two synchronous preview repaints, a posted palette
  message) on every notification of the page's buttons in Default too; gone with the fix - the
  Colors page repaints in 7.0 ms instead of 11.0 ms with identical captures.

## New Inbox items (slug - title)

- `db-viewer-a-click-on-its-menu-bar-while-the-program-closes` - DB Viewer: a click on its menu bar
  while the program closes crashes in CMenuBar (measure:513, severity 7).
