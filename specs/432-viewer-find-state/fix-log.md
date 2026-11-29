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
- `analyze` (2 runs): no CRITICAL / HIGH; MEDIUM U1 (a built-in viewer window opened earlier writes
  its own term back when it closes - last writer wins, existing behaviour) recorded as an edge case
  in the spec; LOW C1 (constitution II: the new start term is the maintainer's decision and the
  built-in viewer's existing behaviour, point 1 gated by *Copy find text*) and T1 (thread
  interleaving not drivable) accepted.

## Implementation

- Interface 110 (`spl_gen.h`): `GetViewerFindStateW`, `SetViewerFindStateW` appended at the end of
  `CSalamanderGeneralAbstract`; `SALVIEWERFIND_CASESENSITIVE / _WHOLEWORDS / _HEXMODE / _REGULAR`,
  `SALVIEWERFIND_TEXTSIZE` (201); `spl_vers.h` history entry, `LAST_VERSION_OF_SALAMANDER 110`,
  `REQUIRE_...` "first shipped after version 0.4.0" (`release.py` rewrites it on the release day).
- Pure rules `src/common/salviewerfind.h` (header-only; the two conversions only with
  `SAL_VIEWERFIND_CONVERTERS`, because the plug-ins' converters have other names):
  `SalViewerFindTermToU8` / `TermToW` (whole or refused, "" on refusal), pack / unpack, apply-write
  (Hex / Regular off), take-for-view. `zip.cpp` asserts that the flag values and
  `SALVIEWERFIND_TEXTSIZE == FIND_TEXT_LEN` agree.
- Core guard `ViewerFindStateCS` (`viewer.cpp`, static `CCriticalSection`) with `ViewerFindStateGet`
  / `Store` and `CViewerFindHistoryLock`: `UpdateInternalViewerData` (controls read into a copy,
  stored with the history under the guard), `OpenViewer` (a copy), the built-in viewer's
  `WM_DESTROY` write, configuration save / load (a copy; the history save / load), `ClearViewerHistory`
  (its data loop; the broadcast outside), the settings import's prepare and apply of the
  viewer history, `HistoryComboBox` (new trailing `historyCS`, held only around the history update -
  after its hex message box - and the list fill) passed by the built-in viewer's `Transfer`.
  `CSalamanderGeneral::GetViewerFindStateW` / `SetViewerFindStateW` (`zip.cpp`).
- Code Viewer: `ViewFile` (main thread) reads the state, takes it by `SalViewerFindTakeForView`, and
  hands it through `CViewerThread` to the new window; `FindText` is a `std::wstring`; the Find dialog
  lifts the edit's limit (`EM_SETLIMITTEXT 0`), reads the whole text, focuses the edit, selects it
  (`EM_SETSEL 0,-1`, and once more posted) and returns FALSE; `DoFind` writes the term and Case /
  Whole words back after posting the search.
- Docs: `architecture/06-plugin-architecture.md` (110 row + paragraph), `CLAUDE.md` interface line,
  manual `configuration_intvw.htm` (*Copy find text* now covers the Code Viewer) and
  `viewer_finding.htm` (the shared term, the selection, the 200-byte limit).

## Checks

- `python tools/check_encoding.py --strict` → `TOTAL: 0 finding(s)`.
- `.\build.cmd` → `BUILD SUCCEEDED` (all plug-ins rebuilt for 110); `.\build.cmd portable` →
  `BUILD SUCCEEDED`. No `.rc` / string change - no `.slt` refresh needed.
- `saltests.exe` → `saltests: 287754 checks, 0 failed` (`TestViewerFind432`: 200 bytes accepted, 201
  refused with "", 66 / 67 CJK, a surrogate pair across the end, NULL / empty, a lone surrogate round
  trip, read into a too small buffer refused with "", undecodable refused, flags, apply-write,
  take-for-view).
- Probe after (`probe/result_after.txt`, portable copy, registry unchanged): **PASS 14, FAIL 0, NOT
  DRIVEN 0** - SELECT, FROMFIND (with Match case and Whole words carried), PANEL, TOBUILTIN, BSELECT,
  FROMBUILTIN, LONGCV ("not found": the whole 300-unit term), LONGCJK, LONGKEEP (the over-long terms
  not stored), REGEX (a regular-expression state not taken), SAVED (`Find Text` = "four"),
  RESTART, both END rows (exit 0, no reports). The rows FROMFIND's flags and REGEX were added after
  `result_before.txt`; the old build no longer exists in the tree - the review's negative control
  covers them.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- **The Code Viewer cut a term longer than 255 UTF-16 units** (`GetDlgItemTextW(..., 256)`, possibly
  inside a surrogate pair) and searched the cut text (severity 4). Measured: LONGCV before - the
  cut term was found in a line without the whole term; after - "Text not found." The term is a
  `std::wstring`, the edit's limit is lifted.
- **`GlobalFindDialog` and `ViewerHistory` were read and changed by several threads without a guard**
  (the Find window, built-in viewer windows, the main thread; severity 3, a torn term or history in
  a rare overlap). All accesses now take `ViewerFindStateCS` (maintainer decision 3 for the state;
  the history by the run's clarification).

## Review

### Review 1 (refute-first agent, 2026-11-29)

Ran: saltests 287,754 / 0; encoding guard 0; probe after on the portable build 14 PASS; **negative
control** - a worktree at 839d4ad0 (before the code change) built portable in its own folder, the
current probe against it: PASS 6, FAIL 8 (FROMFIND, PANEL, TOBUILTIN, FROMBUILTIN, LONGCV, LONGKEEP,
SAVED, RESTART fail; SELECT, BSELECT, LONGCJK and REGEX pass there too - REGEX still tells old from
new because the old state held `f.urth` with Regular on). All four maintainer decisions followed; no
data-loss route; every caller of `GlobalFindDialog` / `ViewerHistory` guarded.

- **MUST 1 - `PRIVACY.md` not updated although what is stored changed**: a Code Viewer term is now
  saved in `Viewer\Find Text` (kept with history off and by *Clear History*) and in `Viewer
  History`. Fixed: the sentence names "the built-in viewer or the Code Viewer" (CLAUDE.md standing
  rule: same change; the storage itself is the maintainer's decision 2 and 4, so the claim follows
  the decision - nothing new is decided).
- **SHOULD 1 - point 3 not reproduced, no failing test behind the selection code**: as the fix-log
  said; the real-keyboard check becomes a line of the release checklist at closing (done in step 8).
- **SHOULD 2 - "the term searched last in any viewer" failed while a built-in viewer window stays
  open** (it wrote the shared state only at `WM_DESTROY`). Fixed: `CM_FINDSET` / an empty-term F3
  stores the confirmed term at once (`viewer3.cpp`, after `InitFindDialog`); spec FR-005a, story 2
  scenario 3; new probe row **BOPEN** (built-in viewer open after its search, a new Code Viewer
  starts with "two") PASS.
- NOTE - the probe infers "found" from no box within 3-4 s: accepted (LONGCV / SAVED show that
  searches run; the dialog text rows show the term).
- NOTE - saltests cover the rules, not the two methods: accepted (the methods are thin wrappers;
  the write refusal is driven by LONGCJK / LONGKEEP).
- NOTE - contract cited `architecture/06-plugin-api.md`: fixed to `06-plugin-architecture.md`
  (contract, plan, tasks).
- NOTE - help "kept until the next start" read as lost at a restart: reworded "also kept for the
  next start".
- NOTE - last writer wins for an earlier-opened built-in window: recorded in the spec.

After the fixes: `.\build.cmd` and `.\build.cmd portable` BUILD SUCCEEDED, saltests 287,754 / 0,
probe `result_after.txt` **PASS 15, FAIL 0, NOT DRIVEN 0**, registry unchanged.

### Review 2 (refute-first agent, 2026-11-29)

Ran: saltests 287,754 / 0; probe on the portable build at HEAD 15 PASS; its own probe variant
(STALE) FAIL. No MUST: all four decisions followed (every access guarded, never across a message
box), no data-loss route, the review-1 fixes correct (the Find-OK store works on the window's own
copy; a stored Hex / Regular term is not taken and the next Code Viewer write switches both off).

- **SHOULD 1 - a closing built-in viewer that never searched put back the term it had read**
  (`WM_DESTROY` wrote its whole copy): Code Viewer "needle" → Alt+F3 (no search) → Code Viewer
  "other" → close the built-in viewer → a new Code Viewer showed "needle". Also at exit (viewer
  windows close before `SaveConfig`), so the saved term could be the stale one. Fixed: the close-time
  write is dropped - the built-in viewer's term changes only through its Find dialog, which now
  stores at OK (review 1); decision 3's "the built-in viewer's existing write takes the guard" holds
  for that write (spec *Clarifications*, FR-005a, edge case). New probe row **STALE**. Negative
  control: the new probe against the review-1 build → STALE FAIL ("two"), 15 PASS / 1 FAIL
  (`probe/result_negative_review2.txt`); after the fix **PASS 16, FAIL 0, NOT DRIVEN 0**
  (`probe/result_after.txt`), registry unchanged.
- NOTE - `spl_gen.h` comment, the contract, `architecture/06`, data model still said "a closed one
  writes its own back": updated.
- NOTE - BOPEN and the selection code have no old-code failure: BOPEN tells old from new by reading
  (the state before it is "other"); the selection is review 1's SHOULD 1 (person check).

After the fixes: `.\build.cmd`, `.\build.cmd portable` BUILD SUCCEEDED; saltests 287,754 / 0;
encoding guard 0.

## Owed to a person

- Ctrl+F from a real keyboard in a Code Viewer window that holds a term: the Find dialog opens with
  the term selected, typing replaces it (the hidden desktop posts the command; the reporter's path
  goes through the WebView2 page's accelerator).
