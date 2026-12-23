# 11 — WebView2 Integration: the Shared Engine Contract

**Status**: binding for every module that embeds WebView2. Established in
feature 065 (`specs/065-mdview-instant-render/`); first consumer is the
mdview plugin (rendering surface since feature 021, keeper + this contract
since 065), second is the codeview plugin (feature 070). Since feature 081
(`specs/081-mdview-shared-webhost/`) **both** run on the shared code in
`src/common/webhost/` — the product carries one implementation of the host,
not one per plugin. If you are adding a WebView2-based plugin (WebGPU surface,
…), this document tells you what you inherit for free and what you must not
break.

**Where the shared code lives (feature 070)**: `src/common/webhost/` —
`webhost.{h,cpp}` (`CTcWebHost`: environment options, the canonical user data
folder, the availability gate, controller creation, the whole settings
lockdown, resource interception with default-deny, the CSP header,
accelerator routing, zoom, background colour) and `webkeeper.{h,cpp}`
(`CTcWebKeeper`). A plugin configures only what `TcWebHostConfig` exposes:
virtual host name, whether scripts and web messages are enabled, what its
interceptor serves, and its key map. Everything else is an invariant of the
shared code and cannot be relaxed per plugin. Contract:
`specs/070-source-viewer-plugin/contracts/webview-host-sharing.md`.

**Status of the migration**: **complete** (feature 081, 2026-09-20). codeview
used `src/common/webhost/` from the start; mdview was converted in 081 and its
own copy (`src/plugins/mdview/webview.{h,cpp}`, `CMdWebHost`) is deleted. Each
plugin keeps only a COM-free `webglue.{h,cpp}` holding what is genuinely its
own — what its interceptor serves, its key map, its keeper identity — and no
plugin includes a WebView2 or WRL header any more. The on-screen regression
pass that only a GUI session can run is recorded as owed in
`specs/081-mdview-shared-webhost/quickstart.md`.

## 1. Why a contract exists

WebView2's process model shares **one browser-process tree**
(`msedgewebview2.exe`: broker + renderer(s) + GPU + crashpad) among all
environments created with the **same user data folder (UDF)**. The first
controller creation spawns the tree (hundreds of ms to seconds — the "cold
start"); every later creation attaches near-instantly; when the last
controller is released, the tree exits after a short grace period.

Feature 065 adds a **keeper** to mdview: at the plugin's first actual view it
creates a hidden environment + controller on the main thread and holds it for
the rest of the session, so the tree stays warm. That warmth is a property of
the *UDF*, not of mdview — any module that follows this contract attaches to
the warm tree and renders instantly whenever any other WebView2 consumer has
already been used in the session.

## 2. The contract (MUST)

1. **Canonical user data folder** — every WebView2 environment in the
   product uses:

   ```
   %LOCALAPPDATA%\Tandem Commander\WebView2
   ```

   Never invent a per-plugin UDF: a different UDF spawns a second, separate,
   cold browser tree and gains nothing from the keeper. The folder holds the
   engine's working data — HTTP and code caches (which can include documents
   and images that were viewed), the cookie, history and web-storage databases
   every profile has. None of it is configuration; deleting the folder while no viewer
   runs is safe. (Corrected in 085: earlier text said "cache only".) (Before 065 mdview used
   `...\Tandem Commander\mdview.WebView2`; 065 renames it and removes the
   old folder best-effort at first view.)

   **The portable edition (feature 428)** keeps the rule "one folder per copy" but the folder is
   `%TEMP%\TandemCommander-portable-<scope>\WebView2` (the copy's session folder, removed when its
   last process exits and, after a crash, at the next start of a portable copy): the engine data
   (27 MB / 373 files measured) never lands on the user's stick or in the profile. The folder is
   never spelled out by a plugin: the host asks the core once per process -
   `SalamanderGeneral->GetUserDataFolderW(SALUSERDATA_WEBVIEW2, …)` (interface 109) - and hands
   it to the shared host with **`TcWebSetUserDataFolder()`** (`src/common/webhost/webhost.h`)
   before the first environment is created; without that call (an older core) `webhost.cpp`
   falls back to the path above. mdview's 065 clean-up of the old folder is skipped in the
   portable edition (it would touch the profile). A new WebView2 plugin MUST make the same call
   at its entry point.

2. **One browser-arguments set** — `AdditionalBrowserArguments` apply only
   when the browser process *starts*. An environment created later in the same
   data folder with **different** arguments is **not** silently ignored, as
   this contract said until feature 450: measured there (runtime 158, two
   instances of the program sharing the folder, the second one's set differing
   by one `--host-resolver-rules` switch), the second instance's viewer reported
   the engine as unavailable (`IDS_ENGINE_UNAVAILABLE`) and closed, in both
   orders; with identical sets both worked. So **changing the set breaks the
   viewers of whichever version starts its engine second while an older version
   runs** — weigh that before extending it (450 left its resolver rule out for
   this reason, `specs/450-prohlizec-souboru-pomaly/research.md` R2). Since feature 081 the set has
   exactly one definition in the tree: **`TcWebBrowserArguments()` in
   `src/common/webhost/webhost.cpp`**, declared in the COM-free `webhost.h` and
   used by the viewer surfaces and by both keepers. (Before 081 the literal was
   written out three times — in mdview's own host, in `webhost.cpp` and in
   `webkeeper.cpp`, whose comment claimed to include the one definition but did
   not.) Guard: the literal `disable-features=msWebOOUI` occurs in exactly one
   file of `src/` - checked on every build by `tools/check_webview_settings.py`
   (450; before, a person ran `rg`). Current set:

   ```
   --disable-background-networking --disable-sync --disable-component-update
   --disable-features=msWebOOUI,msPdfOOUI
   ```

   This set is neutral: it does not disable the GPU process or page-level
   networking — WebGPU works on the default modern Evergreen runtime.
   Extending the set (e.g. a GPU flag) is a **coordinated change to the one
   helper**, never a per-plugin override — an override would work or not
   depending on which plugin happened to start the tree first.

   **One options object** (feature 085). The whole
   `CoreWebView2EnvironmentOptions` object — not only its argument string —
   has one builder: **`TcWebBuildEnvOptions()` in `webhost.cpp`**, declared in
   the internal, WRL-only `src/common/webhost/webenvopts.h` and used by the host
   and the keeper alike (the keeper's own builder was deleted). Unlike the
   arguments, the other options are not silently ignored: *"WebView creation
   fails with `HRESULT_FROM_WIN32(ERROR_INVALID_STATE)` if the specified options
   does not match the options of the WebViews that are currently running in the
   shared browser process"* (Microsoft,
   `CreateCoreWebView2EnvironmentWithOptions`). So a second builder that
   drifted would break the shared tree, not just weaken it. Options set:

   - `AdditionalBrowserArguments` = `TcWebBrowserArguments()`;
   - `IsCustomCrashReportingEnabled = TRUE` — *"Windows won't send crash data
     to Microsoft endpoint"* (privacy defect F4 of feature 083, decided
     2026-10-01). Where the engine then keeps its dumps is not documented and
     was not measured (`ICoreWebView2Environment11::get_FailureReportFolderPath`
     would tell). Consequence, per Microsoft's documentation (not measured): a
     running instance of **0.1.5 to 0.1.8** (the versions that share this
     folder; default `FALSE`) that has started its engine and a newer one cannot
     share a tree; whichever starts its engine second gets
     `ERROR_INVALID_STATE`; its viewer reports the engine as unavailable
     (`IDS_ENGINE_UNAVAILABLE`) and closes, until the other instance closes.
     Accepted.

   Guard: `put_IsCustomCrashReportingEnabled` and `put_AdditionalBrowserArguments`
   occur in exactly one file of `src/` (without `src/common/dep/`) -
   `tools/check_webview_settings.py`, every build (450).

3. **Per-controller settings stay per-plugin** — security lockdown, script
   enablement, zoom, resource interception are configured on each plugin's
   own controllers. mdview's strict lockdown (scripts off, default-deny
   network, see `specs/021-mdview-html-renderer/`) constrains nobody else; a
   WebGPU plugin may enable scripts on *its* controllers. Choose your own
   controller settings deliberately — the lockdown is per-WebView, the
   process tree is shared.

   **Except the settings that act on the whole data folder** (feature 450,
   GitHub #38; contract
   `specs/450-prohlizec-souboru-pomaly/contracts/webhost-datafolder-settings.md`).
   Some settings are per controller in the API but per data folder in effect:
   **reputation (SmartScreen) checking** of one controller acts on the other
   web views of the folder. Measured in 450: the keeper's hidden controller set
   nothing, so with the keeper armed
   every viewer navigation waited on a lookup of its made-up host (cut at 2 s;
   with a slow DNS server every view showed an empty window for 2 s) and its
   address went to `nav-edge.smartscreen.microsoft.com` — although the viewers'
   own controllers had it off since 021; with the keeper off, no view waited
   and none was reported. The engine's exact rule is **not known** (in one
   measured order a controller left at `TRUE` that was created *after* the
   others did not turn it back on) - so never rely on any order: every
   controller sets it. Such settings have **one function**,
   `TcWebApplyDataFolderSettings()` (`webhost.cpp`, declared in the internal
   `webenvopts.h`), and **every creator of a controller calls it** as soon as
   it has the web view: the host in `ApplyControllerReady`, the keeper first
   thing in `ControllerReady`. A new setting of this kind goes into that
   function, never into one creator. Guard: `tools/check_webview_settings.py`
   (every build) fails when `put_IsReputationCheckingRequired` is written
   anywhere else or when a file that creates a controller (`CreateCoreWebView2[Composition]Controller[WithOptions]`)
   does not call the function. An *older* instance running at the same time
   (0.4.0 and before, whose keeper sets nothing) still turns SmartScreen on
   for the folder while it runs, when it started the engine first (measured in 450).

   One navigation rule is **not** per-plugin: the shared host cancels every
   navigation away from the plugin's own document and hands it to
   `OnActivateLink` **only when the engine reports it as user-initiated**
   (`get_IsUserInitiated`, both `NavigationStarting` and
   `NewWindowRequested`; feature 085, privacy defect F3). A document that
   navigates by itself (`<meta http-equiv="refresh">`, script, redirect) gets
   nothing — before 085 it could open the default browser without a click.
   The flag reflects *transient* user activation (a key press or click in
   the last seconds), so a consumer that renders untrusted HTML must also
   remove what can navigate by itself: mdview renames every raw-HTML
   `http-equiv` attribute to `data-tc-equiv` (`htmlgen.cpp`
   `AppendRawHtml`) — with scripts off, the meta refresh is the only such
   way.

   **Host scripts and navigation completion** (feature 430,
   `specs/430-mdview-reload/contracts/webhost-script.md`). `CTcWebHost::ExecuteScript` runs a
   script of the *host* in the current document (`ICoreWebView2::ExecuteScript`); it runs also
   while the document's own scripts are off and changes no setting of the lockdown (measured in
   430: `window.scrollY` read and `window.scrollTo` set on mdview's locked-down page). A consumer
   passes only its own constant text plus numbers it formatted itself - never text from the
   document or the file - and validates the JSON result. `Callbacks::OnNavigationCompleted(latest,
   success)` reports every completed navigation; `latest` is true when the completed navigation's
   address (recorded by navigation id at the gate) is, without its fragment, the address
   `Navigate()` was asked for last - never by the order of the events: the cancelled completion of
   a superseded page can come before the newer navigation's `NavigationStarting` (430 review 1). mdview uses both to keep the scroll
   offset across every rebuild of its page; codeview uses neither.

   **A failed engine process** (feature 497, `specs/497-webview-helper-exit/contracts/webhost-process-failed.md`).
   The host decides by `ProcessFailedKind`, by the pure rule `src/common/salwebprocfail.h`: exits of
   the GPU, utility, sandbox-helper, PPAPI and unknown processes are ignored (the runtime restarts
   them; until 497 they closed every open viewer); a renderer failure (exited, unresponsive,
   sub-frame) reloads the page - at most 2 times in a row of failures less than 60 s apart - and calls the optional
   `Callbacks::OnPageReloading`, where a consumer starts its per-page state over; only a browser
   exit, a renderer beyond the budget, a refused reload or a kind the build does not know call
   `OnProcessFailed` (the consumer reports and closes). A consumer never handles the kinds itself.

4. **Keeper symmetry** — the shared component exists (`CTcWebKeeper`), and
   each WebView2 plugin still arms its **own** instance of it at its **own
   first use** (never earlier:
   zero background work and zero footprint before the plugin's first real
   use is a product rule, spec 065 FR-001). Any one live controller keeps
   the tree warm for all consumers — whichever plugin is used first warms
   the others. Keeper pattern (contract:
   `specs/065-mdview-instant-render/contracts/keeper.md`):
   - hidden, never-shown `WS_EX_TOOLWINDOW` window on the main thread
     (STA + message pump; WebView2 objects are bound to their creating
     thread);
   - environment + controller via the shared options helper; first thing
     once it has the web view, `TcWebApplyDataFolderSettings()` (450 - the
     keeper is a web view of the data folder like any other; see 3);
     `put_IsVisible(FALSE)`, best-effort `TrySuspend` +
     `MemoryUsageTargetLevel(LOW)` (QueryInterface, skip if unavailable);
   - never navigates, never focused, invisible to Alt+Tab/taskbar;
   - all failures silent (no dialogs outside an actual view attempt);
     re-arm at the next use after `BrowserProcessExited`, a `ProcessFailed` of the browser
     or of the keeper's own renderer, or of a kind the build does not know - a helper process the
     runtime restarts leaves it armed (497, `salwebprocfail.h`);
   - disarmed on the plugin's config toggle-off, in
     `CPluginInterface::Release`, and at process exit;
   - user-facing opt-out: mdview persists `CONFIG_KEEPREADY`
     (`REG_DWORD`, default 1) — mirror the pattern in your plugin.

5. **The lift is done; a third consumer only adds itself** — the host, the
   options helper and the keeper live in `src/common/webhost/` and both
   existing plugins use them (070 lifted the code and built codeview on it,
   081 moved mdview across). A third WebView2 consumer therefore **never
   copies anything**: it adds `webhost.cpp` and `webkeeper.cpp` to its
   `.vcxproj`, `..\..\..\common\webhost` to its `.props` include path, fills a
   `TcWebHostConfig` (virtual host, scripts/web messages, what its interceptor
   serves, its key map, its trace name) and gives its keeper a window class
   name no other plugin uses. Everything else is an invariant it inherits. If
   it needs something the config does not expose, that is a coordinated change
   to the shared host — reviewed with every consumer in mind — never a local
   fork. A core-hosted keeper service exposed through the plugin API remains
   deliberately deferred (it would bump `LAST_VERSION_OF_SALAMANDER`).

## 3. Build/source checklist for a new WebView2 plugin

- **Sources**: add `..\..\..\common\webhost\webhost.cpp` and `webkeeper.cpp`
  as `ClCompile` items (they compile against the consuming plugin's own
  precompiled header, as they do in `mdview.vcxproj` and
  `codeview.vcxproj`), and `..\..\..\common\webhost` to
  `AdditionalIncludeDirectories`.
- **SDK**: vendored at `src/common/dep/webview2/` (headers +
  `WebView2LoaderStatic.lib` x86/x64, v1.0.4078.44, BSD-3). Runtime is the
  Evergreen OS component — never distributed. Follow `mdview.props` or
  `codeview.props`: include dir + `lib\$(ShortPlatform)` + link
  `WebView2LoaderStatic.lib;shlwapi.lib;ole32.lib;version.lib`; `WINVER`
  ≥ `0x0A00`.
- **COM/WRL confinement**: `<wrl.h>`/WebView2 headers are included **only** in
  `src/common/webhost/webhost.cpp` and `webkeeper.cpp`, with the debug `new`
  macro suspended (`#pragma push_macro("new")` / `#undef new` /
  `#pragma pop_macro("new")`) — WRL's implements.h is incompatible with the
  leak-tracking macro. A plugin's own glue stays COM-free; the guard is
  `rg '^\s*#\s*include\s*[<"](wrl\.h|WebView2\.h)' src/plugins/` finding
  nothing.
- **Availability gate**: check
  `GetAvailableCoreWebView2BrowserVersionString` before relying on the
  engine and provide a graceful fallback (mdview falls back to the internal
  text viewer).
- **Threading**: create environment/controller on an STA thread with a
  message pump; all calls on that thread. Viewer-style windows may each own
  a thread (mdview's thread-per-window); the keeper lives on the main
  thread.
- **DPI mode** (feature 424, GitHub #29): WebView2 starts the browser in the
  DPI mode of the thread that creates the environment
  (`--embedded-browser-webview-dpi-awareness`), and a system-aware process
  fixes its scaling at its own start, so a system-aware browser started after
  a display-scaling change drew the page larger, offset and cut off. Every
  environment is created per-monitor v2 (`CTcWebPerMonitorDpiScope` inside
  `CTcWebHost::Create` and `CTcWebKeeper::Arm`; all environments on the folder
  must agree: an environment of the other mode is created, but its controller
  fails with `ERROR_INVALID_STATE`; so a 0.3.0-or-older instance with its
  engine running and a newer one cannot both show a viewer). A window hosting a `CTcWebHost` runs per-monitor v2 on its
  own thread (`TcWebEnterPerMonitorDpiThread`), maps a rectangle from the core
  with `TcWebSystemRectToPerMonitor`, and handles `WM_DPICHANGED`
  (`TcWebApplyDpiChanged` + its own metrics). The process default stays system
  aware (it is what a plug-in's own thread starts in); since feature 536 the
  core's own window threads are per-monitor v2 too (`SalDpiEnterThread`,
  `src/saldpi.h`), and the rectangle the core hands to a viewer is still in
  system coordinates (`SalDpiRectToSystem`), so the mapping above stays.
  Contract: `specs/424-webview-dpi-awareness/contracts/webhost-dpi.md`.
- **Displaying local content**: prefer mdview's pattern — private virtual
  host + `WebResourceRequested` default-deny interception, navigation
  cancelled except for the document (see
  `specs/021-mdview-html-renderer/` and `webview.cpp`).

## 4. References

- `specs/065-mdview-instant-render/contracts/keeper.md` — keeper API,
  invariants, § Sharing contract (authoritative wording)
- `specs/065-mdview-instant-render/research.md` — R1 (cold-start anatomy),
  R2 (what pins the browser process), R4 (footprint), R5 (argument
  identity), R9 (UDF neutralization rationale)
- `specs/021-mdview-html-renderer/` — rendering-surface security lockdown
- `specs/081-mdview-shared-webhost/` — the second half of the lift: what moved,
  what each plugin keeps, and the on-screen checklist for the regression pass.
  `contracts/mdview-host-config.md` is worth reading before writing a `Serve`
  callback — it documents the one trap (the host reads `TcWebResponse::Data`
  *after* the callback returns, so the buffer must outlive the call).
- `src/common/webhost/webhost.{h,cpp}`, `webkeeper.{h,cpp}` — the
  implementation; `src/plugins/{mdview,codeview}/webglue.{h,cpp}` — the two
  worked examples of a per-plugin configuration
