# Fix log - 430-mdview-reload

Backlog item `prohlizec-markdown-refresh` (GitHub #35): *View > Refresh* (F5), *Automatic
refresh*, and every rebuild of the Markdown Viewer's page keeps the scroll offset.

## Measured at HEAD (main fa700a08, before the feature)

By reading (Grep over `src/plugins/mdview/` and `src/common/webhost/`):

- `InitViewer` (`viewer.cpp`): the accelerator table has no `VK_F5`; the engine's own browser keys
  are off (`AreBrowserAcceleratorKeysEnabled(FALSE)` in `webhost.cpp`), so F5 does nothing.
- `RenderDocument` (the only read of the file) runs only from `OpenFile`.
- No `ReadDirectoryChangesW` / `FindFirstChangeNotification` in the plug-in.
- `ShowDocument`: `DocVersion++` and `Navigate(DocVersion, fragment)` - a new
  `doc.html?v=<n>`, which opens at the top; the related item's gap for scheme, Follow System
  Theme, View Source, Remote Images, Page Width, a new find term.
- `CTcWebHost` (`webhost.h`) has no script call, no navigation-completed callback, no `Reload`.

Reachable: F5 in an open Markdown Viewer window (default configuration) - nothing happens.
`BL verify` recorded it.

Baseline build: `.\build.cmd` (Debug x64) on main fa700a08 - BUILD SUCCEEDED, 35 s.

## Maintainer decisions (spec *Clarifications*)

All ten followed as binding. Excepted: closing the related item
`markdown-viewer-a-scheme-width-or-view-source-change-shows` - a run never changes another item's
status (SKILL §0.4); it goes into the closing report as owed to the maintainer (the item's *Notes*
say the maintainer closes it).

## Work log

### Shared host (T002)

`src/common/webhost/webhost.{h,cpp}`: `CTcWebHost::ExecuteScript(script, done)` (alive-guarded
completion, never after `Destroy`), `Callbacks::OnNavigationCompleted(latest, success)` (`latest` =
the completion's `NavigationId` equals the last own-document navigation the gate let start). The
Code Viewer sets neither; its behaviour is unchanged (regression probes below).

### Feasibility of the host script (T003, research R1) - measured before relying on it

Not a separate probe: the first rows of `probe/reload430_probe.ps1` on the Debug build are the
measurement. With the page locked down (scripts off, feature 021 content policy), after 15 posted
wheel notches the seam log shows `read 3000` (the host script read `window.scrollY`), and after
the rebuild `restore 3000.00` + `after 3000` (the value read back after `window.scrollTo`), and
the PrintWindow capture of the page is pixel-identical to the one before (0 pixels changed). So
`ExecuteScript` runs on the locked-down page and the CSP does not block it. Negative control: the
same rows on the build without the feature show the page back at the top after a scheme change
(112,212 pixels changed).

### Pure rules (T004, T005)

`src/common/salviewrefresh.h` - `SalParseScrollOffset`, `SalFormatScrollOffset`,
`CSalScrollKeep`, `CSalReloadWait`; `saltests` `TestViewRefresh430`. Debug build:
`saltests: 287674 checks, 0 failed`. Negative control: `CSalScrollKeep` without "a fragment while
loading drops the target" and `CSalReloadWait` with 2 retries instead of 3 -> `8 failed` (lines
29183, 29223-29246); the header restored.

### Viewer (T006 - T010)

- `ShowDocument` / `OnReady` / a new find term go through `NavigateKept` (the scroll-keep sequence);
  a find term with a match navigates with its fragment (no offset over the jump); Find Next stays a
  same-document jump.
- `ReadSource` is the read of the first open, shared by `Reload(automatic)`. One change in an
  error path of the first open: a file above the 20 MB gate whose `ReadFile` failed showed an empty
  source page; it now shows the "Cannot open" placeholder like every other failed read.
- F5: the window's accelerator table and the key map of the page (`webglue.cpp`), View > Refresh,
  View > Automatic Refresh (checked), `IDS_RELOAD_ERROR` box (the path, `GetErrorText`, UTF-8,
  `%s` replaced by hand), at most one per window.
- `g_autoRefresh` / `AutoRefresh` REG_DWORD (missing or another type -> off), the Configuration
  checkbox `IDC_CFG_AUTOREFRESH`, `SetAutoRefresh` posts `WM_USER_AUTOREFRESHCHNG` to every window.
- The watch: an overlapped `ReadDirectoryChangesW` on the folder, a thread-pool wait posting
  `WM_MD_WATCH`, the records filtered by `SalNameOrderEqualCI` (long and 8.3 name), the 300 ms
  timer `MD_RELOAD_TIMER`, `StopWatch` at close / option off / another file.
- Trap met: a Bash here-document collapsed `\t` and `\n` in the new `lang.rc2` strings into a real
  tab and real line breaks (rule 123) - found in the diff, fixed with the editor.

### Probe (T011)

`probe/reload430_probe.ps1` through `tools\run_on_hidden_desktop.ps1`:

- before (`build\tandemcommander\Release_x64`, the 0.4.0 tree's mdview - newer than the last
  mdview change of 2026-11-14): `result_before_rows.txt` - PASS 5, FAIL 16 (the passing rows are
  the ones that expect nothing to happen: SCROLL, AUTO-OFF, NEIGHBOUR and the two END rows).
- after (Debug): `result_after_rows.txt` - **PASS 21, FAIL 0, NOT DRIVEN 0**; registry restored
  and identical. Offsets: F5 3000 -> 3000 (0 px), SCHEME 3000 -> 3000 both ways (0 px), RAPID one
  read for 3 rebuilds, SOURCE 3000 -> 3000, AUTO reload 319 ms after the write, BURST 10
  notifications -> 1 reload, RENAME (File.Replace) 1 reload, NEIGHBOUR nothing, SAME `reload same`
  without a navigation, LOCKED 2 failed tries then the reload, no box, GONE 4 tries then one box
  after 1330 ms, the page unchanged, RECREATE, CLAMP 3000 -> 1470, TWO-WIN both windows follow
  either toggle, CFG `AutoRefresh = 0x1` stored, PERSIST the option in force after a restart.
- Probe fixes on the way: `File.Replace` with `$null` got `""` from PowerShell (`[NullString]::Value`);
  the registry search used a wrong key name (`Plugins Configuration\MDVIEW`).

### Code Viewer unchanged (T012)

- `specs/424-webview-dpi-awareness/probe/dpi424_probe.ps1` on the Debug build: PASS 7, FAIL 0
  (both viewers: awareness, geometry, WM_DPICHANGED).
- 262 `specs/262-codeview-code-tables/probe/cvtab262_probe.ps1`: first run 2 PASS / 6 FAIL - the
  Encoding menu listed no conversion tables because the fresh Debug folder had never been built
  with `full` (the runtime data `convert\`); after `build.cmd full`: **PASS 16, FAIL 0** (the
  result file holds the second run). Not a regression of the feature.

## Translations (stop-rules §2.13, module `mdview`)

- Step 0 - entries of `git diff $(git merge-base main HEAD) -- src/plugins/mdview/lang/lang.rc2
  src/plugins/mdview/mdview.rh2`: new strings 2018 `IDS_MENU_VIEW_REFRESH` "Re&fresh\tF5", 2019
  `IDS_MENU_VIEW_AUTOREFRESH` "&Automatic Refresh", 2196 `IDS_RELOAD_ERROR`; dialog 310
  (`IDD_CFG`): new controls 312 `IDC_CFG_AUTOREFRESH` "&Automatic refresh" and 3002
  `IDC_STATIC_3` (the explanation), the dialog 66 -> 110 high, OK / Cancel moved down. No changed
  English text of an existing id (step 2 not needed); no leftover `english_fallback` rows (0 in
  every `.origin`).
- First pass: the checkbox was one line, "&Automatic refresh: reload a file when it changes on
  disk" (56 characters). The translations came back 64 - 95 characters long; `translate.layout`
  widens a control only up to the dialog's edge (259 dlu), so most of them would have been cut.
  Redesigned like the *Keep ready* option above it - a short checkbox and a wrapping explanation
  (spec *Clarifications* amended); the `.slt` / `.origin` files reset to the branch and the refresh
  run again from step 1. The explanation came back up to 166 characters (de) - three lines of 245
  dlu (25 high) instead of two, so no language is cut.
- Commands: `.\build.cmd`; `src\vcxproj\build_langs.cmd --export-templates --module mdview`;
  dry run `python -m translate.merge --module mdview --templates <repo>\build\tandemcommander\translator\templates --formality prefer_more --dry-run`
  -> **5 unique gaps, ~269 chars** in each of the 8 enabled languages (= the 5 new entries); the
  real merge with `--budget 6304` -> DeepL characters sent 2,376 (the first, discarded pass: 4 gaps,
  1,656 characters); validation failures 0, duplicate accelerators 0; after the geometry change
  the merge again with 0 gaps (no DeepL); `python -m translate.slt --verify` -> round-trip
  byte-exact for every file (298 files).
- Read back (all 8 languages, the 5 entries). Pins in `translations/ui-overrides.json`, module
  `mdview`, note `_feature_430`:
  - `IDS_RELOAD_ERROR` de / fr / nl / hu: "could not be read again" came back as "failed once
    more" (de "konnte erneut nicht", fr "de nouveau pas", nl "kon opnieuw niet", hu "ismét nem");
    cs / sk: the perfective "naposledy načtený / načítaný obsah"; hu "a néző" (a spectator) ->
    the module's name "Markdown Viewer";
  - `IDS_MENU_VIEW_AUTOREFRESH` nl: "verversen" while Refresh and the checkbox say "vernieuwen".
- Layout drift committed with the feature (rule of §2.13): changed geometry rows outside the
  entries per language - cs 12, de 3, fr 9, nl 4, hu 8, ro 5, sk 5, es 6 (they include the moved OK /
  Cancel and the dialog's height); `controls widened to fit: 29` over the 8 languages.

## Findings fixed on the way (severity <= 5, stop-rules rule 11)

- **The informal register in existing mdview texts** (severity 3, measured while reading the module
  back): 48 `IDS_PLUGIN_DESCRIPTION`, 50 `IDS_PLUGIN_BUGREP`, 53 `IDS_VIEWER_OPENWNDS`, 2202
  `IDS_TOO_LARGE` used du / tu / je / tú-forms in de, fr, nl and es (e.g. de "Möchtest du sie
  schließen?", es "¿Quieres cerrarlas?") although the corpus is formal (245). Before: `grep -E
  '\b(du|dich|Möchtest)\b' translations/german/mdview.slt` -> 4 rows (similar in fr / nl / es).
  Fix: 16 pins (4 texts x 4 languages) with the formal forms (Sie, vous, u, usted); after: the same
  greps find nothing in the four strings; the merge applied them as `human`.

## Checks (after the translations, Debug)

- `python tools/check_encoding.py --strict` -> TOTAL: 0 finding(s)
- `.\build.cmd full` -> BUILD SUCCEEDED, 189 language modules
- `saltests.exe` -> saltests: 287674 checks, 0 failed
- `reload430_probe` on the full build -> PASS 21, FAIL 0, NOT DRIVEN 0 (result_after_rows.txt)
- `cvtab262_probe` -> PASS 16, FAIL 0; `dpi424_probe` -> PASS 7, FAIL 0

## Review

### Review 1 (independent agent, refute-first)

Re-ran the probe (21/0), saltests, the encoding guard; drove F5 to the frame (PASS); checked the
ten decisions (all followed; the excepted part's reason is §0.4) and the host's callers (codeview
uses neither addition). Findings and what was done:

- **MUST - a rebuild while the previous page is loading lost the offset** (the page at the top).
  `latest` was decided by event order (the last `NavigationStarting` id); the cancelled
  completion of the superseded page can arrive *before* the newer navigation's
  `NavigationStarting`, was taken as the latest (success false) and dropped the target.
  Reproduced by the reviewer (1 of 6 hits) and by the new probe row **LOADRACE** (a scheme change,
  a spin of 0-30 ms, the change back, 40 pairs) on the build before the fix:
  `result_race_before_rows.txt` - second rebuild during the load 32 times, **offset lost 14
  times**. Fix: the host records each own-document navigation's address by navigation id and
  reports `latest` only when the completed navigation's address equals - without the fragment -
  the address `Navigate()` was asked for last (`SalSameDocumentAddress`,
  `src/common/salviewrefresh.h`, 10 saltests checks; an unrecorded id is never the latest; the map
  is bounded). After: LOADRACE second rebuild during the load 33 times, **offset lost 0 times**.
  Contract and architecture 11 updated.
- **SHOULD - F5 inside the page not driven**: rows **PAGEF5** (F5 posted to the page's render
  widget, the engine's AcceleratorKeyPressed + `webglue.cpp` key map) and **FRAMEF5** (the frame's
  accelerator table). FRAMEF5 PASS. PAGEF5 got no reload - and its control, F9 (in the same key
  map since 021) posted the same way, changed nothing either: posted keys do not reach the
  engine's accelerator event on the hidden desktop. PAGEF5 is **NOT DRIVEN**, a line of the
  release checklist (a real F5 with the focus in the page).
- NOTE - rebuild routes without a row: rows **WIDTH** (Wide and back), **FOLLOWSYS** (twice),
  **REMOTEIMG** (twice) added - 3000 -> 3000, 0 px against the capture before. (First attempt
  failed for a probe reason: the backed-up configuration stores Page Width = Wide, so "Wide" was
  no change; the probe now sets Normal first and compares with a capture taken just before.)
- NOTE - stale comments ("a rebuild opens the page at the top") in `viewer.cpp` above
  `SelectPageWidth` and in `viewer.h` (`PageWidth`): corrected.
- NOTE - the open folder handle: measured with `probe/dirhandle430.ps1`
  (`result_dirhandle.txt`): with a handle like the watch's, renaming the watched folder, deleting
  a file in it and deleting the folder are allowed; **renaming its parent is refused**. That is
  the nature of a folder watch (the core's panel watch and Explorer's do the same) and it holds
  only while a viewer window with Automatic refresh on shows a file there - recorded as a limit
  (CHANGELOG). A "safely remove" of the folder's drive would be refused the same way: the watch
  now registers its handle for device notifications (as `snooper.cpp` does) and releases itself
  on `DBT_DEVICEQUERYREMOVE` / `REMOVEPENDING` / `REMOVECOMPLETE` (severity 4, fixed here; a USB
  removal cannot be driven on this machine - a line of the release checklist).
- NOTE - an automatic reload's error box can hold off an installer's unattended close until
  someone clicks OK: accepted - every viewer box behaves so (feature 088/143, fail-safe, nothing
  lost); the box comes only after four failed reads of a file that went away.
- NOTE - the watch can stop silently (a broken watch, a drive removal) while the menu stays
  checked; F5 or switching the option starts it again - documented in the code, a limit in the
  CHANGELOG entry.
- NOTE - the "before" run (Release build, no seam) is weak where rows read the seam: true; its
  real negative controls are the pixel rows (SCHEME / RAPID 112,212 px) and LOADRACE before the
  fix (14 lost) - stated in the closing report.

Checks after the fixes: `.\build.cmd` BUILD SUCCEEDED; `saltests: 287684 checks, 0 failed`;
`reload430_probe` **PASS 26, FAIL 0, NOT DRIVEN 1** (PAGEF5), registry restored and identical.

### Review 2 (independent agent, refute-first, with review 1's findings)

No MUST. Re-ran on the branch HEAD build: `reload430_probe` PASS 26 / FAIL 0 / NOT DRIVEN 1 (LOADRACE:
34 second rebuilds during a load, 0 lost), saltests 287684 / 0; enumerated the callers (every
rebuild through `NavigateKept`, `OpenFile` once per window, codeview untouched, `BroadcastMessage`
posts); all ten decisions followed. Its own probes showed no defect: a watch overflow (ok, 0 bytes
-> treated as a change, the next read issued), UNC folders (`\\?\UNC\localhost\C$` opens), a flash
to the top (12 F5 + 12 View Source rounds, ~55 PrintWindow frames each, never at the top - the
composition, not the screen), a reload while minimized (3000 -> 3000, 0 px after restoring).

- **SHOULD - focus theft by an automatic reload, not proven**: the host's `NavigationCompleted`
  called `MoveFocus` for every navigation; before 430 nearly always after the user's own action,
  now also for a reload of a background viewer while the user types in an editor (the hidden
  desktop has no foreground window, so it could not be decided there). Fixed in the host:
  `MoveFocus` at a completed navigation only when the viewer's root window is the foreground
  window (`GetForegroundWindow() == GetAncestor(parent, GA_ROOT)`); both viewers forward
  `WM_SETFOCUS` to the page (mdview `viewer.cpp`, codeview `viewer.cpp:1240`), so the focus still
  lands in the page when the user comes back. A line of the release checklist (an editor in the
  foreground keeps the keyboard while the viewer reloads).
- NOTE - a save by rename (`MoveFileEx(REPLACE_EXISTING)`) onto the file fails while the viewer's
  read holds it open (any reader - an indexer, an antivirus - does the same; the writer keeps its
  temporary file; `ReplaceFile` and writing in place succeed): a limit in the CHANGELOG entry.
- NOTE - the Configuration dialog applied its stale checkbox when a viewer's menu had changed the
  option while the dialog was open: fixed - OK changes the option only when the user changed the
  checkbox (the state shown is kept in `DWLP_USER`). (*Keep ready* behaves as before.)
- NOTE - closing steps and the release checklist lines: done at closing.
- NOTE - unattended close: confirmed nothing is used after it is freed (accepted in review 1).

Checks after the fixes: `.\build.cmd` BUILD SUCCEEDED; `reload430_probe` PASS 26, FAIL 0, NOT
DRIVEN 1; `copy408_probe` (keyboard focus rows) PASS 19, FAIL 0, NOT DRIVEN 1 (SHOWN, as in its own
record); `dpi424_probe` PASS 7, FAIL 0. No third review: review 2 had no MUST; its SHOULD fix and
the dialog fix are two guarded lines, re-checked by the three probes above.
