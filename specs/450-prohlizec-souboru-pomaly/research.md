# Research - 450 F3 shows an empty viewer window before the content appears

All measurements: WebView2 Runtime 158.0.4370.45, Windows 11, hidden desktop, a separate
instance with its own engine data folder (`WEBVIEW2_USER_DATA_FOLDER`) and a net-log
(`WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS`, appended to the product's arguments). The step-3
runs are in `backlog/items/prohlizec-souboru-pomaly/evidence/` (copied to `evidence/` of this
feature at closing).

## R1 - What makes each view wait (measured at 4e4ebfa9)

**Decision**: the cause is reputation (SmartScreen) checking left on by the engine keeper's
hidden controller; turn it off on every controller through one shared rule.

**Rationale**:

- The viewers' host (`ApplyControllerReady`, `src/common/webhost/webhost.cpp`) sets
  `ICoreWebView2Settings8::put_IsReputationCheckingRequired(FALSE)` since the lockdown of feature 021.
- The keeper (`CTcWebKeeper::ControllerReady`, `src/common/webhost/webkeeper.cpp`) applies no
  setting at all; its controller keeps the default `TRUE`.
- With the keeper armed, the engine sends every view's address to
  `nav-edge.smartscreen.microsoft.com` (run `run`, views 1 and 2), and the navigation waits on a
  non-speculative resolution of `codeview.invalid:443` that is cut at 2.00 s (run `run5`, the
  lookup slowed to 7.3 s): content at **+2.01 s on 3 of 3 views**.
- With the Code Viewer's keeper off (`KeepReady=0`, run `run6`), the same slow lookup gives no
  SmartScreen request, no non-speculative resolve and content at **+57 ms**.
- So the setting is effectively per engine data folder: one controller with it on turns it on
  for the others. The fix must reach every controller, and a rule that lives in one function
  called by every creator is the only form that cannot drift again (the drift is exactly what
  happened between the host's lockdown and the keeper, which feature 065 added and 070 moved into the shared host).

**Alternatives considered**:

- *Set it only in the keeper* - the smallest diff, but two copies of one invariant: rejected,
  the drift is the defect.
- *Rename the made-up hosts to `*.localhost`* (the reviewer's first suggestion; WebView2Feedback
  #2381 measured ~2 s to tens of ms): resolves locally, so the lookup wait would vanish even with
  SmartScreen on - but it changes the page's origin (`https://codeview.localhost`), and a
  request the interceptor does not answer could then reach a server listening on the user's own
  machine (a `.invalid` name can never resolve). It also leaves SmartScreen sending each view's
  address to Microsoft, against `PRIVACY.md`. Rejected (clarification of 2026-12-04).
- *A custom scheme* (`tc-codeview://`, `ICoreWebView2EnvironmentOptions4` custom scheme
  registrations): a new environment option - every environment of the data folder must carry
  the same registrations (the options mismatch of R2 and 085), the content policy and the
  interception would be rewritten. Larger than the defect; rejected.
- *A native (Scintilla / Lexilla) viewer*: not wanted now (the maintainer, 2026-12-04).
- *"If the wait is in controller creation an address change will not help"* (the reviewer):
  on this machine the measured 2 s lies between the navigation start and the page's first
  resource request (`run5`), i.e. after the controller exists. This feature's probe measures
  F3 to content, which includes controller creation (cold and warm), before and after the fix,
  so a remaining delay in creation would show there.

## R2 - May the browser arguments get a resolver rule (FR-003)?

**Decision**: no. FR-003's rule (`--host-resolver-rules="MAP codeview.invalid ~NOTFOUND, MAP
mdview.invalid ~NOTFOUND"` in `TcWebBrowserArguments()`) is left out; FR-004 wins, as FR-003
itself provides.

**Rationale** (measured 2026-12-04, `f3pair.ps1`, two instances of the Release build sharing
one engine data folder, the second instance's arguments differing by the resolver rule):

| Order | First instance | Second instance |
|---|---|---|
| without the rule first, with it second (`old-first`) | views work | its Code Viewer shows *engine unavailable* and closes |
| with the rule first, without it second (`new-first`) | views work | its Code Viewer shows *engine unavailable* (dialog `Code Viewer`) and closes |
| control: identical arguments | views work | views work |

So an instance of 0.4.0 and an instance of a build with a changed argument set cannot both use
the engine; whichever starts its engine second loses its viewers until the other one closes.
`architecture/11` section 2.2 claims that arguments of later environments "are silently
ignored" - measured wrong on this runtime; the contract is corrected by this feature.

**Alternatives considered**: a per-process data folder (would split the shared warm tree - the
whole point of 065/070/081), the rule only when no other instance runs (racy, untestable).
Both rejected; the resolver rule is not needed once R1 is fixed (`run6`: +57 ms with a 2.7 s
speculative lookup, which runs beside the navigation and does not gate it).

## R3 - Runtimes without `ICoreWebView2Settings8`

**Decision**: skip the setting when the interface is missing (as the host has done since 021), read it back when it
is there; a debug build traces a mismatch.

**Rationale**: the interface exists since runtime 1.0.1245 (2022); the product's minimum is
far above it in practice, but a missing interface must never make a view fail. Without the
interface there is no way to switch SmartScreen off per controller, so nothing more can be
done; the program's arguments do not carry a SmartScreen switch (and R2 forbids adding one).

## R4 - Where the helper lives and when the keeper calls it

**Decision**: `bool TcWebApplyDataFolderSettings(ICoreWebView2* webview)` in `webhost.cpp`,
declared in the internal, WRL-only `webenvopts.h` next to `TcWebBuildEnvOptions()` (the one
place for things every web view of the data folder must agree on). The keeper calls it right
after it gets its web view, before it registers handlers or suspends; the host calls it inside
its settings lockdown in place of the 021 lines.

**Rationale**: the keeper is created during the first view (the measured race of the
Edge Cases): the earlier its setting is written, the shorter the time during which a viewer's
navigation can be checked. The keeper never navigates, so its own navigations are not the
issue; what matters is the folder-wide effect.

**Alternatives considered**: a host-side "settings policy" object passed to the keeper
(more API for one flag); the keeper creating its controller through `CTcWebHost` (changes the
keeper's life cycle, 065/070 contracts). Rejected.

## R5 - The guard (FR-006)

**Decision**: `tools/check_webview_settings.py`, run by `build.cmd` on every build, with
`tools/test_check_webview_settings.py` (negative controls). It checks, in the code of `src/`
(not `src/common/dep/`, comments and string literals stripped):

1. `put_IsReputationCheckingRequired` is written in exactly one place, in `webhost.cpp`;
2. every file that creates a controller (`CreateCoreWebView2Controller`) calls
   `TcWebApplyDataFolderSettings(` - so a third creator cannot forget it;
3. `put_AdditionalBrowserArguments` and `put_IsCustomCrashReportingEnabled` appear in one file
   only, and the argument literal (`disable-features=msWebOOUI`, raw text) in one file only -
   the two `rg` guards architecture/11 asks a person to run, made automatic.

**Rationale**: the defect was an invariant held by convention in two places; a build-time check
turns the next drift into a build failure. Precedent: `check_portable_regsites.py` (428 / 443).

## R6 - How "content" is measured without a product change

**Decision**: the probe takes the wall-clock time just before it posts `CM_VIEW` and the
net-log's time of the page's request for its content (`https://codeview.invalid/text`,
`https://mdview.invalid/doc.html`); net-log time + `constants.timeTickOffset` = Unix ms. A
SmartScreen request is any URL request to a host ending in `smartscreen.microsoft.com`.

**Rationale**: works on the build before and after alike, adds nothing to the product
(clarification of 2026-12-04).

## Limits (carried to the closing report)

- The 2 s cut explains a 2 s wait per view on this runtime, not the reporter's "maybe 10 s";
  what else his machine costs (engine start, antivirus scanning the engine's processes) is not
  something the program can remove. The reply asks for a measurement.
- A concurrently running 0.4.0 (or older) instance whose keeper is armed still turns SmartScreen
  on for the shared data folder while it runs; it ends with that instance.
