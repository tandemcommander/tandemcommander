# Contract - settings every web view of the engine data folder must share (feature 450)

Internal to `src/common/webhost/` (no plug-in API change, `LAST_VERSION_OF_SALAMANDER` unchanged).

## Function

```cpp
// webenvopts.h (internal, WRL-only; include after WebView2.h)
bool TcWebApplyDataFolderSettings(ICoreWebView2* webview);
```

- Applies every per-controller setting that the engine applies to the **whole engine data
  folder** when any one web view of it asks for it. Today one: reputation (SmartScreen)
  checking off - `ICoreWebView2Settings8::put_IsReputationCheckingRequired(FALSE)`.
- Returns `true` when every setting is in force (read back), `false` when the runtime lacks the
  interface or a read-back differs. A `false` never fails the caller: the view goes on as
  before (runtimes without `ICoreWebView2Settings8` cannot switch SmartScreen off per
  controller). A debug build traces a read-back mismatch (`TRACE_E`).
- `webview == NULL` → returns `false`, does nothing.
- Defined once, in `webhost.cpp`.

## Callers (every controller the product creates)

| Creator | Where | When |
|---|---|---|
| viewers' host | `ApplyControllerReady` (`webhost.cpp`) | inside the settings lockdown, before the first navigation |
| keeper | `CTcWebKeeper::ControllerReady` (`webkeeper.cpp`) | right after `get_CoreWebView2`, before handlers and `TrySuspend` |

A new creator of a controller calls it as well; `tools/check_webview_settings.py` fails the
build when a file that creates a controller (`CreateCoreWebView2[Composition]Controller[WithOptions]`) does not.

## Invariants checked by the build (`tools/check_webview_settings.py`)

In the code of `src/` without `src/common/dep/` (comments and string literals do not count):

- G1 `put_IsReputationCheckingRequired` occurs exactly once, in `src/common/webhost/webhost.cpp`;
- G2 every file that creates a controller (`CreateCoreWebView2[Composition]Controller[WithOptions]`) also calls
  `TcWebApplyDataFolderSettings(` (a call, not the definition or declaration), and at least one
  such file exists;
- G3 `put_AdditionalBrowserArguments` and `put_IsCustomCrashReportingEnabled` occur in one file
  each; the argument literal `disable-features=msWebOOUI` (raw text, comments included) occurs in
  one file.

Exit 0 = all hold; 1 = a finding (each listed); 2 = bad usage. `--root <dir>` scans another
tree (tests). `--help` explains it.

## Not changed

`TcWebBrowserArguments()`, `TcWebBuildEnvOptions()` and every other setting: an argument or
option that differs between two instances sharing the data folder breaks the viewers of the
second one (research R2).
