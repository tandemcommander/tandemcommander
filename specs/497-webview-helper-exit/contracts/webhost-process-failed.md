# Contract - process failures in the shared WebView2 host and keeper (feature 497)

Internal to the plug-ins that compile `src/common/webhost/` (codeview, mdview). Not plug-in ABI.

## Host (`CTcWebHost`)

- The host registers one `ProcessFailed` handler per web view. It reads `ProcessFailedKind` and calls
  `SalWebViewerProcFailDecide` (`src/common/salwebprocfail.h`) with its own reload budget:
  - `SWPF_IGNORE`: nothing happens (a trace line only);
  - `SWPF_RELOAD`: the host calls `ICoreWebView2::Reload()` when the web view shows its document;
    otherwise (the renderer died before the document loaded - the view shows `about:blank`, which the
    gate would cancel) it navigates to the address `Navigate()` was asked for last, and when none was
    asked for yet it does nothing (review 2); on success it calls
    `Callbacks::OnPageReloading` (optional, may be empty) on the viewer's thread; on failure it
    calls `Callbacks::OnProcessFailed`;
  - `SWPF_FAIL`: `Callbacks::OnProcessFailed` - "the engine cannot keep this view": the viewer
    reports and closes, as before 497.
- `OnProcessFailed` keeps its signature and meaning; it is no longer called for a kind the rule
  ignores or reloads.
- `OnPageReloading`: the page is about to load again; per-page state of the viewer starts over.
  The reloaded page raises the ordinary navigation events (`NavigationStarting` passes the gate -
  same document address; `OnNavigationCompleted(latest = true, ...)`).

## Keeper (`CTcWebKeeper`)

- `ProcessFailed`: `SalWebKeeperProcFailDecide(kind)` → `SWKF_DISARM` posts `TC_KEEPER_DIED` (as
  before), `SWKF_STAY` does nothing.
- `BrowserProcessExited` (environment): always `TC_KEEPER_DIED` (unchanged).
- The re-arm at the next view is unchanged (065 / architecture 11 §4).

## The rule (`salwebprocfail.h`)

| Kind | Viewer | Keeper |
|---|---|---|
| 0 browser exited | fail | disarm |
| 1 renderer exited | reload (budget) | disarm |
| 2 renderer unresponsive | reload (budget) | stay |
| 3 sub-frame renderer exited | reload (budget) | stay |
| 4 utility, 5 sandbox helper, 6 GPU, 7 PPAPI plug-in, 8 PPAPI broker, 9 unknown process | ignore | stay |
| other value, unreadable (-1) | fail | disarm |

Budget: per host instance, at most 2 reloads in a row; a renderer failure less than 60 s after the
previous one continues the row, 60 s without one starts a new row.
