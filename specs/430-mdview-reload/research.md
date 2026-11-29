# Research - 430 mdview reload, keep the scroll position

## R1 How the viewer reads and sets the scroll offset on a page that runs no scripts

- **Decision**: a host-side `ICoreWebView2::ExecuteScript` added once to the shared host
  (`CTcWebHost::ExecuteScript`). Read: `window.scrollY`; set: `window.scrollTo(0, y)` after the
  new document's `NavigationCompleted`.
- **Rationale**: Microsoft's reference of `ICoreWebView2Settings::put_IsScriptEnabled`: "This only
  affects scripts in the document. Scripts injected with ExecuteScript runs even if script is
  disabled." The content policy header of the page (`script-src` absent, `default-src 'none'`)
  governs the document's scripts; a host-injected script is evaluated by the engine itself. The
  claim is measured before it is relied on (task T003, feasibility probe on the built viewer: the
  value read back after `scrollTo` equals the value set; a negative control that reads before
  scrolling gives 0). The item's decision names this mechanism as the preferred one.
- **Alternatives**: `Reload()` with the engine's own scroll restoration - no control over the
  offset, does not fit the cache-busting `?v=<n>` addresses and a View Source / scheme rebuild
  is a different document; the DevTools protocol (`Runtime.evaluate`) - the same engine path as
  ExecuteScript with a larger API; an anchor element at `top: <y>px` plus a fragment - no script,
  but it lengthens a page shorter than the offset (the clamp of the decision would not hold).
- **Security**: the scripts are constants of the plug-in plus one number the viewer formatted
  itself; nothing of the document reaches them. The document cannot redefine `scrollY` or
  `scrollTo` because it runs no script; a named element cannot shadow a window attribute. A result
  that is not a finite number >= 0 is ignored (nothing is restored). Document scripts stay off; the
  lockdown read-back (`AssertLockdown`) is unchanged.

## R2 Which navigation completed

- **Decision**: the host remembers the id of the last navigation of its own document that it let
  start (`NavigationStarting`, `get_NavigationId`) and reports every `NavigationCompleted` to the
  plug-in with `latest` = that id matches and the engine's `IsSuccess`. The viewer restores only on
  the latest one.
- **Rationale**: a rebuild while the previous page is loading starts a second navigation; the
  first one completes (cancelled) before the second - restoring then would be lost or applied to
  the wrong page. FR-006.
- **Alternative**: counting navigations - breaks if the engine reports a cancelled navigation
  differently; comparing `get_Source` - the source moves at commit, not at the start.

## R3 Watching the file

- **Decision**: per viewer window, an overlapped `ReadDirectoryChangesW` on the file's folder
  (`FILE_NOTIFY_CHANGE_FILE_NAME | LAST_WRITE | SIZE`, not recursive), issued on the viewer thread;
  its event is waited for by a thread-pool wait (`RegisterWaitForSingleObject`) whose callback
  only posts a message to the window. The window filters the records by the file's name
  (`SalNameEqualOrdinalCI`, the long and the short form), re-issues the read, and runs the 300 ms
  wait. An overflow (no records) counts as a change. `CancelIoEx` + `UnregisterWaitEx(...,
  INVALID_HANDLE_VALUE)` stop it (window close, option off, plug-in unload through the window
  close).
- **Rationale**: names tell the open file from its neighbours (FR-010); a save by rename shows as
  `FILE_ACTION_RENAMED_NEW_NAME` with the file's name; the posted message reaches the window also
  inside its modal loops (menu, find box), and no thread of its own has to be queued for the
  plug-in's unload.
- **Alternatives**: `FindFirstChangeNotification` - no names, every neighbour's change wakes the
  viewer; polling the file's time stamp - the decision speaks of change notifications; a thread
  per window - one more thread the unload must wait for.

## R4 Reading the file again

- **Decision**: the read of the first open is split out (`ReadSource`: open shared read/write/
  delete, size gate 20 MB, cap 64 MB) and used by the first open and every reload. A failed
  reload keeps `DecodedText` and the page; the first open keeps its "Cannot open" placeholder.
- **Error text**: the viewer's message box with the file path and `GetErrorText(err)` (UTF-8 in
  the product) and the new string `IDS_RELOAD_ERROR`.

## R5 Pure rules and their tests

- `src/common/salviewrefresh.h` (header-only: mdview includes it, saltests tests it):
  - `SalParseScrollOffset` - the JSON result of the read, strict;
  - `SalFormatScrollOffset` - the number for `scrollTo`, locale-free;
  - `CSalScrollKeep` - the rebuild / read / navigation / restore sequence (R2, FR-004 - FR-006);
  - `CSalReloadWait` - the 300 ms wait, the 3 retries, the open error box (FR-011, FR-012).
