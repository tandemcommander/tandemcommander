# Contract - host scripts and navigation completion in the shared WebView2 host (feature 430)

A coordinated change of `src/common/webhost/webhost.{h,cpp}` under
`architecture/11-webview2-integration.md` §2.5. Both consumers (mdview, codeview) compile it; only
mdview uses it.

## API (webhost.h, COM-free)

```cpp
// CTcWebHost::Callbacks
std::function<void(bool latest, bool success)> OnNavigationCompleted;

// CTcWebHost
bool ExecuteScript(const std::wstring& script,
                   std::function<void(bool ok, const std::wstring& resultJson)> done);
```

- `ExecuteScript` runs a **host** script in the current top-level document
  (`ICoreWebView2::ExecuteScript`). It runs also when the document's scripts are off - that is the
  point; it does not switch document scripts on and changes no setting of the lockdown.
  Returns false (and never calls `done`) when there is no web view or the engine refused the call
  at once. Otherwise `done` is called exactly once on the host's thread with the engine's result
  as JSON (`ok` = the engine reported success), unless the host was destroyed first - then never.
- Only the consumer's own constant script text may be passed, plus numbers it formatted itself;
  never text taken from the document or the file.
- `OnNavigationCompleted` is called for every `NavigationCompleted` after the host's own focus
  handling. `latest` is true when the completed navigation is the last navigation of the
  consumer's own document that the navigation gate let start (`get_NavigationId`); `success` is
  the engine's `IsSuccess`. A consumer that does not set it sees no change.

## Invariants kept

- `IsScriptEnabled`, web messages, the content policy header, the navigation gate, default-deny
  serving and the lockdown read-back are unchanged.
- The Code Viewer does not set `OnNavigationCompleted` and never calls `ExecuteScript`: its
  behaviour is unchanged.
- No WRL or WebView2 header outside `webhost.cpp` / `webkeeper.cpp`.
