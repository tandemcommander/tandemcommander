# Fix log - 432-viewer-find-state

Backlog item `prohlizec-souboru-vylepseni-hledani` (GitHub #27): Code Viewer search - reuse the Find
window text and the last term, select it. Maintainer decisions: option A (interface 110, a read and a
write method), the core's state is the one shared state, any thread with one guard, the write adds to
`ViewerHistory` (spec *Maintainer decisions*, all binding).

## Measurement at e78aaeb9 (main, before any change)

By reading (2026-11-29):

- `src/plugins/codeview/viewer.cpp` `CViewerWindow::CViewerWindow` sets `FindText[0] = 0`,
  `FindCase = FindWholeWord = FALSE`; `ViewFile` (main thread) passes only name, placement, lock and
  the enumeration source to `CViewerThread`; nothing reads the core's state (points 1 and 2 present).
- `FindDlgProc` `WM_INITDIALOG`: `SetDlgItemTextW`, check boxes, `ThemeApplyToDialog`, `return TRUE`
  (no explicit selection); `IDOK`: `GetDlgItemTextW(hDlg, IDC_FIND_TEXT, d->Text, 256)` - a longer
  term is cut (finding on the way, part of *Expected* "never cut").
- Core `GlobalFindDialog` (`salamdr1.cpp`): accessed without a guard by `CFindDialog::UpdateInternalViewerData`
  (Find thread), `OpenViewer` (`viewer2.cpp`), `WM_DESTROY` (`viewer3.cpp`, viewer thread), config
  save / load (`mainwnd2.cpp`, main thread). `ViewerHistory` changed by `HistoryComboBox` (Find
  thread, built-in viewer threads), `ClearViewerHistory`, `SaveHistory` / `LoadHistory`, the settings
  import (`cfgimport.cpp`).
- `UpdateInternalViewerData` runs in `OnViewFile` before `SendMessage(WM_USER_VIEWFILE)`, which calls
  the plug-in's `ViewFile` synchronously in the main thread - reading the state in `ViewFile` sees the
  Find window's *Containing*.

Hidden-desktop probe on the unchanged build: see *Probe before*.

## Probe before

The maintainer's own Tandem Commander was running (elevated, started from Explorer at 18:49), so the
probe does not use the registry: `-Portable` copies the portable Debug build (`build.cmd portable`,
the unchanged tree) to `%TEMP%\tc432\TC` and seeds its settings file from an export of the current
configuration (English, no exit question, no viewer find state). Registry compared before / after:
unchanged.

```text
powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\432-viewer-find-state\probe\result_before.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\432-viewer-find-state\probe\cvfind432_probe.ps1 -Exe build\tandemcommander\Debug_x64_portable\tandemcommander.exe -Label before -Portable"
```

`probe/result_before.txt`: PASS 5, FAIL 8.

- FROMFIND FAIL: F3 in a Code Viewer opened from the Find window's results opens an empty Find
  dialog (point 1 present).
- PANEL / FROMBUILTIN / LONGKEEP / RESTART FAIL: every new window starts empty (point 2 present);
  TOBUILTIN FAIL: the built-in viewer shows "haystack" (the Find window's copy), not the Code
  Viewer's later "other"; SAVED FAIL: the saved term is the built-in viewer's "two", not the Code
  Viewer's "four".
- LONGCV FAIL: a 300-unit term is read as 255 units and the cut term is found in a line that does not
  hold the whole term (the "never cut" part of *Expected* reproduced).
- SELECT PASS, BSELECT PASS: **point 3 does not reproduce** with the posted command - both dialogs
  open with the whole term selected (`EM_GETSEL 0..6`, `CB_GETEDITSEL 0..8`): the dialog manager selects the
  edit it focuses after `WM_INITDIALOG` returns TRUE. The reporter's Ctrl+F comes from a real keyboard
  through the WebView2 page (`AcceleratorKeyPressed` posts `WM_COMMAND` while the browser's window
  holds the focus) - a path the hidden desktop cannot drive. The feature therefore selects the term
  explicitly (independent of the dialog manager's focus handling) and a release-checklist line asks a
  person to confirm with a real Ctrl+F.
- Measured on the way: a Code Viewer search does not move the caret shown in the status bar (the
  find highlight is the page's), so the probe uses the "not found" box and the Find dialog's text as
  its observables.

## Decisions of the run (spec *Clarifications*)

- UTF-16 interface, Hex / Regular switched off on write, direction kept, empty refused, the Code
  Viewer's term a `std::wstring`, read once per window, write at every search with a non-empty term,
  Markdown Viewer not joined, `ViewerHistory` under the same guard.
