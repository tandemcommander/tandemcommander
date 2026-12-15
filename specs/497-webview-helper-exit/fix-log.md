# Fix log - 497 webview-helper-exit

Backlog item `a-webview2-helper-process-exit-closes-the-web-viewers-and` - "A WebView2 helper-process
exit closes the web viewers and drops the keeper". No maintainer decisions (the item has no
`## Decisions`).

## Measurement before the change (main at 9b9d5d0f)

Sites found by name (the item's line numbers had moved):

- `src/common/webhost/webhost.cpp` `add_ProcessFailed` handler: ignores the event arguments, calls
  `cb.OnProcessFailed()` for every kind.
- `src/plugins/codeview/viewer.cpp` `cb.OnProcessFailed` → `CViewerWindow::EngineFailed`: box
  `IDS_ENGINE_UNAVAILABLE`, then `WM_CLOSE`.
- `src/plugins/mdview/viewer.cpp` `cb.OnProcessFailed` → `WM_APP + 1` → `EngineFailed`: box, then
  `DestroyWindow` (the item said "falls back to its text view" - not on this path: it reports and
  closes like the Code Viewer).
- `src/common/webhost/webkeeper.cpp`: `ProcessFailed` and `BrowserProcessExited` both post
  `TC_KEEPER_DIED` → `Disarm`.

Reachable: F3 on a source file / Markdown file opens the viewer (default configuration, keeper on);
any process of the engine that exits raises `ProcessFailed` on every web view of the environment.

Probe written for it: `probe/wvfail_probe.ps1` + `probe/run_wvfail.cmd` (one instance with its own
engine data folder `WEBVIEW2_USER_DATA_FOLDER` under `%TEMP%\tc497`, F3 by a posted `CM_VIEW`, one
process type of THAT instance's `msedgewebview2.exe` tree killed - found by the parent chain from the
instance's pid; keeper armed = its hidden window `TandemCvKeeperWnd` / `TandemMdKeeperWnd` exists;
registry key exported before, imported after and compared by hash; refuses while any
`tandemcommander.exe` runs). The before build is `build\tandemcommander\Debug_x64_before497\` (a copy
of the Debug build of 9b9d5d0f, `*.pdb` etc. left out).

```text
powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\497-webview-helper-exit\probe\result_before.txt -CommandLine "specs\497-webview-helper-exit\probe\run_wvfail.cmd before all"
```

| Row | Before (9b9d5d0f) |
|---|---|
| GPU process killed under the Code Viewer | box "WebView2 runtime is not available ...", viewer closed, keeper disarmed |
| GPU process killed under the Markdown Viewer | the same |
| utility processes (2) killed, Code Viewer | the same |
| renderers killed, Code / Markdown Viewer | the same; no renderer comes back |
| renderers killed 3 times, Code Viewer | ends at the first kill (box, closed) |
| browser process killed (control) | box, viewer closed, keeper disarmed; next F3 works and re-arms - PASS |

### Probe development (findings on the way, recorded)

- First draft read "viewer alive" while the box was still up (the viewer closes after the answer):
  now the probe reads the box, answers it as a user would, then reads the viewer.
- **Negative control that did not fail**: a PrintWindow (`PW_RENDERFULLCONTENT`) capture compared
  before / after a renderer kill showed 0.09 % different pixels on the build before the change, with
  no renderer left - the capture returns the last composed frame, not the crashed page. Dropped; a
  reload is proved by a renderer coming back and by the host's Debug seam (below).
- The probe instance writes into the shared key while it runs although it is ended with
  `Stop-Process` (measured: panel paths, the `plugins.ver` stamp, a plug-in menu name, the update
  check's times - the same as feature 450 recorded), so the probe always imports the export back and
  compares the hash. Seen in passing: the File Comparator's stored `Configuration` blob of the Debug
  build carries `0xFE` / `0xCC` bytes after the font name's terminating zero (the Debug CRT's
  `strcpy_s` fill and uninitialised padding) - bytes nobody reads, no user effect, not a defect;
  not fixed.

## Design (spec *Clarifications*)

- Pure rule `src/common/salwebprocfail.h`: viewer - GPU / utility / sandbox helper / PPAPI plug-in /
  PPAPI broker / unknown-process exits → ignore; renderer exited / unresponsive / sub-frame exited →
  reload, at most 2 in a row of failures less than 60 s apart (review 1), then fail; browser exit, an unreadable kind (-1) or a kind newer than
  the SDK of this build → fail (as before). Keeper - browser exit, own renderer exit, unknown /
  unreadable → disarm; everything else → stay armed. `webhost.cpp` asserts at compile time that the
  constants equal the SDK's `COREWEBVIEW2_PROCESS_FAILED_KIND_*`.
- The host reloads (`ICoreWebView2::Reload` on the sender) and calls the new optional
  `Callbacks::OnPageReloading`; a refused reload → `OnProcessFailed`. Code Viewer: `PageReady =
  FALSE` (the reloaded page posts `ready`, which re-sends the init); Markdown Viewer:
  `ScrollKeep.Reset()` (a scroll read the dead renderer never answers would otherwise leave every later
  rebuild waiting).
- `OnProcessFailed` keeps its signature (the item's *Approach* - pass the kind to the viewers - was a
  suggestion; one policy in the host is architecture 11's rule).
- Debug-only probe seam `HostProbeSeam` in `webhost.cpp`: with `TC_WEBHOST_PROBE_LOG` set it appends
  `<host> failed kind=<n> action=...`, `<host> reloading`, `<host> completed latest=.. ok=..` and
  `<host> message` (own-origin page message) - ASCII, no document text; a path longer than the buffer
  is refused, never cut. Release builds compile nothing of it.
- `architecture/11-webview2-integration.md`: §2.3 *A failed engine process*, §2.4 keeper re-arm
  wording.

## Checks

| Check | Command | Result |
|---|---|---|
| encoding guard | `python tools/check_encoding.py --strict` | `TOTAL: 0 finding(s)` |
| WebView settings guard | `python tools/check_webview_settings.py` | OK (2 controller creators) |
| build | `.\build.cmd` | `BUILD SUCCEEDED` |
| saltests | `build\tandemcommander\Debug_x64\saltests\saltests.exe` | `saltests: 659612 checks, 0 failed` |
| negative control | the rule's class function returning "fatal" for every kind (as before 497), saltests rebuilt | `100 failed` (all in `webprocfail497_tests.inc`); restored, rebuilt, 0 failed |

Trap met: restoring the header with `Copy-Item` kept the copy's older time stamp, so the next build
compiled nothing and saltests still showed the 100 failures - the restored header was touched and
everything rebuilt (0 failed).

## Probe after the change

```text
powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\497-webview-helper-exit\probe\result_after.txt -CommandLine "specs\497-webview-helper-exit\probe\run_wvfail.cmd after all"
```

| Row | Before | After |
|---|---|---|
| gpu-code (no box, viewer stays, keeper armed, host decided ignore kind=6) | FAIL | PASS |
| gpu-md (the same, kind=6) | FAIL | PASS |
| utility-code (the same, kind=4 twice) | FAIL | PASS |
| renderer-code (no box, viewer stays, renderer back, the document completed ok after `reloading`, page message) | FAIL | PASS |
| renderer-md (the same, no script on that page: completion only) | FAIL | PASS |
| renderer-limit (kills 1-2 reload, kill 3 → box + decided fail) | FAIL | PASS |
| browser-code (control: box, closed, keeper disarmed, next view re-arms) | PASS | PASS |
| registry restored identical | PASS | PASS |

After (`probe/result_after.txt`): 39 CHECK rows, 0 FAIL. Before (`probe/result_before.txt`): 33
rows, 24 FAIL - every GPU / utility / renderer row (the seam rows too: that build has no seam; the
renderer-limit row ends at its first kill, the viewer is gone) - and the browser control and the
registry row PASS. A probe bug met on the way: an empty seam (the before build) made
`[array]::IndexOf` throw on `$null` - the lines are now always an array; both runs repeated.

Regression - the 081 probe, all scenarios (smoke, 9 hostile fixtures, keeper warmth over 65 s, crash
re-arm, 10 close-during-cold-start cycles, cross-plugin warmth), through
`specs/450-prohlizec-souboru-pomaly/probe/regress450.ps1 -English` (own engine folder, registry
export / import; the fixtures copied from `specs/081-mdview-shared-webhost/fixtures/security` to
`%TEMP%\md081` first): **24 PASS, 0 FAIL**, registry identical
(`probe/result_regress081_after.txt`).

Not driven: an unresponsive renderer (no real input reaches the page on the hidden desktop) - the
rule's checks cover the decision (reload, reload, fail at 15 s intervals); the host path is the one
of the renderer-exit rows. Not owed to a person (the item's *Expected* names the GPU row, which runs).

## Review

### Review 1 (independent, refute-first) - no MUST, 1 SHOULD, 5 NOTE

Re-ran the measurement itself: `before gpu-md` reproduces (4 FAIL), `after all` 39 rows / 0 FAIL;
saltests 0 failed; callers (codeview, mdview only) checked; no maintainer decisions.

- **SHOULD 1** (`salwebprocfail.h`, the reload budget) - a fixed 60 s window counted from its first
  reload: a page whose renderer dies more than 30 s after each load reloaded forever (failures at 0,
  31, 62, 93 s → reload, reload, new window, reload ...), and a burst across the window's end reloaded
  4 times in 61 s (FR-004 said at most 2 within 60 s). **Fixed**: a row of renderer failures, each
  less than 60 s after the previous one (`LastFailure`, updated by every renderer failure, also a
  failing one); at most 2 reloads in a row; 60 s without one starts a new row. saltests cases for 31 s
  spacing, 59 s spacing over an hour (exactly 2 reloads), the 0/59/60/61 s burst, 60 s spacing (always
  a reload). Negative control - the window logic put back with the new tests: **17 failed**
  (lines of the 31 s, 59 s and burst cases among them); restored, touched, rebuilt: 0 failed
  (659,634 checks). spec FR-004 / SC-004 / scenario 3 / clarification, plan, research R4, data model,
  contract and architecture 11 say "in a row" now. Probe after re-run: 39 rows, 0 FAIL.
- **NOTE 3** (`webhost.cpp`) - "Release builds compile nothing of it" was not true: the function body
  was compiled out but the call's string arguments were still built on every navigation and message.
  **Fixed**: `HOST_PROBE_SEAM(line)` expands to `((void)0)` in Release, the function exists only in
  Debug. Measured: `build.cmd release` BUILD SUCCEEDED; the Release `codeview.spl` / `mdview.spl`
  hold 0 copies of `TC_WEBHOST_PROBE_LOG`, ` reloading`, ` completed latest=` (Debug: 1 each).
- NOTE 2 (`mdview/viewer.cpp`, `ScrollKeep.Reset()`) - a rebuild in flight when the renderer dies
  during the offset read is dropped once (the reload shows the current text; a pending Find jump and
  the kept offset are lost once; later rebuilds work). Accepted: the spec's clarification already
  says the reloaded page opens as a new one; a renderer death exactly during the read is rare.
- NOTE 4 - an unresponsive renderer: a same-site `Reload()` may stay in the hung process, so a hung
  page now reports at its third report (about 30 s after the first) instead of the first. Accepted
  (the spec's clarification); not drivable on the hidden desktop.
- NOTE 5 - the renderer rows kill every renderer, the keeper's too; no row shows a viewer-only
  renderer exit with the keeper staying armed. Not required by the item; the keeper's rule for its
  own renderer is in saltests.
- NOTE 6 - T016 still open at the time (closing records) - done at closing.

### Review 2 (independent, refute-first) - no MUST, no SHOULD, 5 NOTE

Re-ran: `before gpu-code` 4 FAIL; `after all` 0 FAIL; saltests 0 failed; encoding and WebView
guards clean. Its own negative control (the header + the 497 tests in a harness outside the
repository, 160 checks): every mutant fails - the pre-review-1 window 17, keeper never disarming on
its own renderer 1, GPU fatal 14, the limit off by one 14, the quiet-time edge 14, `LastFailure` not
updated on a failing row 17. Release `.spl` files hold no seam string. Both review 1 fixes confirmed.

- **NOTE 1** (`webhost.cpp`, the reload) - `Reload()` reloads what the web view shows; a renderer
  that dies before our document ever loaded leaves `about:blank`, whose reload the navigation gate
  cancels silently: a blank viewer, no box, the Code Viewer waiting for `ready` for ever (before 497:
  the box). **Fixed**: the host reloads only when the view shows its document
  (`get_Source` starts with `baseUrl`); otherwise it navigates to `lastNavigateUrl`; with nothing
  asked for yet it does nothing (the plugin's first `Navigate()` starts a renderer of its own; Debug
  seam line `nothing to reload`). Not drivable on the hidden desktop (a race of a few milliseconds
  between the controller and the first navigation); the measured path (the view shows its document
  → `Reload()`) is unchanged: probe after re-run 39 rows, 0 FAIL.
- **NOTE 2** (`codeview/viewer.cpp`) - after a reload the status bar kept the caret position and the
  find count of the dead page. **Fixed**: `OnPageReloading` also resets them (line 1, column 1, no
  find) and repaints the status, as `OpenFile` does for a new page.
- NOTE 3 - the GPU / utility rows prove the viewer stays and the host ignored the failure, not that
  the page paints and responds afterwards (screenshots cannot tell on the hidden desktop). Owed to a
  person as one line of the release checklist (end the GPU process in Task Manager while a Code
  Viewer is open: the page still draws and scrolls).
- NOTE 4 - stale wording in *Design* ("within 60 s") - fixed.
- NOTE 5 - closing records still open at the time - done at closing.

Checks after the review 2 fixes: `build.cmd` BUILD SUCCEEDED; saltests 659,634 checks, 0 failed;
probe `after all` 39 rows, 0 FAIL (`probe/result_after.txt`).

### Review 3 (independent, refute-first) - no MUST, no SHOULD, 4 NOTE

Re-ran the measurement and the checks; both review 2 fixes confirmed. Only severity 1-3 findings,
so by the rule for such a round nothing more is changed in this feature:

- NOTE 1 (`webhost.cpp`, the reload) - when the renderer dies while a newer Markdown navigation is in
  flight, `Reload()` reloads the older address that is shown; its completion is not the latest, so the
  next rebuild opens at the top once (the content is current). **Inbox item**
  `a-renderer-reload-during-a-markdown-rebuild-opens-the-page` (severity 2, source `review:497`).
- NOTE 2 - the "nothing to reload" path still counts a reload of the budget: no visible effect (the
  plugin's first navigation starts a renderer of its own). Recorded in the same Inbox item.
- NOTE 3 - the Release build had not been rebuilt after the review 2 fixes. Done at closing:
  `build.cmd release` exit 0 (up to date: the Release `codeview.spl` / `mdview.spl` are newer than
  the review 2 sources) and both hold 0 copies of `TC_WEBHOST_PROBE_LOG`.
- NOTE 4 - closing records still open at the time - done at closing; clang-format alignment of the
  new code is not enforced by the build (recorded only).
