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
