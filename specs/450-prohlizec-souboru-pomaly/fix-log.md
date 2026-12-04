# Fix log - 450 F3 shows an empty viewer window before the content appears (GitHub #38)

Backlog item `prohlizec-souboru-pomaly`; related item
`the-rendering-engine-keeper-leaves-smartscreen-reputation` (the cause, fixed here by the
maintainer's decision of 2026-12-04).

## Step 3 - measured at main 4e4ebfa9 (before the feature)

Release x64 build of the HEAD sources (built 2026-12-04 08:37), WebView2 Runtime 158.0.4370.45,
Windows 11, ESET Endpoint Security 13.1.2036, hidden desktop, a separate instance with its own
engine data folder, a net-log through `WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS`. Scripts and
outputs: `evidence/` (copied from the item).

| Run | Variant | Result |
|---|---|---|
| `run` | as shipped | every F3 a new renderer; SmartScreen POST `nav-edge.smartscreen.microsoft.com/api/browser/edge/navigate/3` on views 1 and 2 |
| `run2` | `MAP codeview.invalid ~NOTFOUND` | no DNS work for the host; content normal |
| `run3` | DoH feature flag | ignored by WebView2 - no result |
| `run4` | PAC fetch hanging 21 s | content at +34 ms: proxy resolution and the SmartScreen response do not gate the content |
| `run5` | host mapped to a `.local` name failing after 7.3 s | non-speculative resolve of `codeview.invalid:443` cut at 2.00 s; **content at +2.01 s on 3 of 3 views**; SmartScreen POST right after |
| `run6` | as run5, Code Viewer `KeepReady=0` | no SmartScreen request, no non-speculative resolve, **content at +57 ms** |

Cause: `CTcWebKeeper::ControllerReady` (`src/common/webhost/webkeeper.cpp`) applies no setting;
its controller keeps `IsReputationCheckingRequired = TRUE`, which turns SmartScreen on for
every web view of the data folder although the viewers' host sets it FALSE (lockdown of feature 021).

## R2 - the pair experiment (resolver rule in the browser arguments?)

`f3pair.ps1` (evidence/), Release build, two instances sharing one data folder; the second
differs in its arguments by `--host-resolver-rules="MAP codeview.invalid ~NOTFOUND, MAP
mdview.invalid ~NOTFOUND"`:

| Order | Instance A (first) | Instance B (second) |
|---|---|---|
| old-first (B has the rule) | F3 works, again after B | F3: window, then dialog *Code Viewer* (engine unavailable), 0 engine processes of its own |
| new-first (A has the rule) | F3 works, again after B | the same dialog |
| control (identical arguments) | works | works |

Consequence: the resolver rule (item Approach B, FR-003) is left out - FR-004 (a running 0.4.0
must not break this version's viewers) wins as FR-003 provides. architecture/11 §2.2
("arguments of later environments are silently ignored") is measured wrong and corrected.

## Before build

`build/tandemcommander/Debug_x64_before450`: a copy of the Debug x64 build of the branch at
9a274c0c (no `src/` change since main 4e4ebfa9), without `Intermediate/`, `saltests/` and debug
symbols. Used by the before rows of every probe and by the pair test.

First attempt failed: the Debug tree's language modules other than English were from 2026-10-03
(only `build.cmd full` builds them), and the probe instance (the user's language is Czech)
stopped at a message box "czech.slg ... is not valid language file" - the probe saw no main
window. `build.cmd full` (13 s, sources unchanged) refreshed them; the copy was made again
(`robocopy /MIR`, the executable and `codeview.spl` hash-identical to `Debug_x64`). The probe
now ends its instance when the main window does not appear (it had left one behind).

## Implementation

- `src/common/webhost/webhost.cpp`: `bool TcWebApplyDataFolderSettings(ICoreWebView2*)` - sets
  `ICoreWebView2Settings8::put_IsReputationCheckingRequired(FALSE)`, reads it back, `TRACE_E`
  when it is still required, returns whether in force (false also for NULL and for a runtime
  without the interface). `ApplyControllerReady` calls it in place of the 021 lines.
- `src/common/webhost/webenvopts.h`: its declaration (internal, WRL-only header).
- `src/common/webhost/webkeeper.cpp`: `CTcWebKeeper::ControllerReady` calls it right after
  `get_CoreWebView2`, before the handlers and `TrySuspend`.
- `tools/check_webview_settings.py` (G1 one writer of the setting, G2 every controller creator
  calls the function, G3 one home of the arguments / options) + `tools/test_check_webview_settings.py`
  (16 tests); `build.cmd` runs it after the licence check.
- `architecture/11-webview2-integration.md`: section 2 item 2 corrected (a differing argument set
  is not ignored - measured, R2), guards made automatic; item 3 gains "settings that act on the
  whole data folder"; the keeper bullet of item 4 names the call.
- `PRIVACY.md`: unchanged. Its sentence "turns off ... SmartScreen checks" (line 460) is true
  only from this build on: before it, the keeper left them on (the before rows below: 4
  SmartScreen requests per session). Not a text change (FR-007); the CHANGELOG entry says it.
- The resolver rule (FR-003) is left out (R2). Edge cases by reading the code: no
  portable-specific branch in `src/common/webhost` (only the folder path differs; every probe
  run uses its own folder); a runtime without `ICoreWebView2Settings8` skips the setting
  (`As()` fails -> false, the caller traces and goes on).

## Probe 450 - before / after (hidden desktop, `probe/run450.cmd`)

Lookup of both made-up hosts slowed (mapped to `tcnope7731.local`, which takes ~7.3 s to fail -
the after net-log shows the 7.25 s preconnects, so the condition held); limit 500 ms; content =
the page's request `codeview.invalid/text` (Code Viewer) or `mdview.invalid/favicon.ico`
(Markdown Viewer: its document is the intercepted main navigation and is not a URL request in the
net-log - measured; the favicon follows the commit).

| Scenario | Before (`Debug_x64_before450`) | After (`Debug_x64`) |
|---|---|---|
| keeper (default): a, b, a, c.md, b | **2285, 2042, 2050, 2074, 2037 ms**; SmartScreen 4; FAIL | **283 (cold), 72, 71, 87, 73 ms**; SmartScreen 0; PASS |
| nokeeper (KeepReady=0 both) | 264, 246, 247, 256, 264 ms; SmartScreen 0; PASS | 297, 260, 254, 268, 255 ms; SmartScreen 0; PASS |
| burst: 10 views open 1.2 s each right after start | **no content on any of 10** (the navigation still waited when the window closed); FAIL | 278 (cold), then 66-82 ms on 9 of 9; SmartScreen 0; PASS |
| rearm: engine killed, then b.txt, c.md | - | 238 ms, 99 ms (after the keeper re-armed); engine running again; PASS |
| no dialog / keeper warm 60 s after close / registry restored | PASS | PASS |

The nokeeper rows before the fix are the control: without the keeper the old build was already
fast - the keeper's setting was the whole cause (also in the Markdown Viewer).

Probe fixes on the way: the net-log is rewritten by every new engine (no keeper: one per view) -
the probe keeps each finished one (`netlog.<n>.json`) and `netlog450.py` merges them; `reg import`
reports success on stderr, which PowerShell 5.1 with `Stop` turned into a terminating error
before the restore check (the import itself had run) - fixed; the registry is exported before
and imported after every run and compared (the user's own instance was running all day; one
value it wrote meanwhile, `"Z"="Z:\\Pavel"`, was new and survived the import - lines the probe
cannot have written are listed, not failed).

## FR-004 - an older instance at the same time (`probe/runpair450.cmd`)

The before build and this build in one engine data folder, both with the same extra arguments:

| Order | Result |
|---|---|
| old-first | no dialog in either instance, the new instance used the shared tree (0 own engine processes); content old 2238, new 2096, new .md 2071, old again 2048 ms; SmartScreen 4 - the old keeper turns it on for the folder (limit) |
| new-first | no dialog; content new 263, old 116, old .md 93, new again 72 ms; SmartScreen 0 - the old instance's keeper, armed after the new one's, did not turn it back on (observed, not explained) |

FR-004 / SC-005 hold: nothing fails; with an older instance that started the engine first, this
build's views wait as before until that instance ends (limit, CHANGELOG and reply).

## Regression probes (SC-003)

| Probe | Before | After |
|---|---|---|
| 081 `mdview_probe.ps1 -Scenario all` (through `probe/regress450.ps1 -English`: own engine folder, registry export/import, language English for the run) | 24 checks, 0 failed | 24 checks, 0 failed |
| 262 `cvtab262_probe.ps1`, 408 `copy408_probe.ps1`, 424 `dpi424_probe.ps1`, 430 `reload430_probe.ps1` | NOT DRIVEN | NOT DRIVEN |

262 / 408 / 424 / 430 refuse to run while any `tandemcommander.exe` runs (`REFUSED:
tandemcommander.exe already runs`, their own guard for the user's registry); the maintainer's
installed instance ran through the whole session (pids 41620, then 44088). Not bypassed; owed
to a person (release checklist).

Findings fixed on the way (severity 2, probe tooling): the 081 probe counted the two visible
windows Windows 11 build 26300 gives every GUI process (`UAC_InputIndicatorOverlayWnd`, `UAC Input
Indicator`) as viewers - smoke/open read an empty title, smoke/zoom/source/scheme and
hostile/01 failed on both builds alike (also with English titles). `Get-AnyViewer` skips them now;
afterwards 24/24 on both builds. A language-dependent title match (English "Markdown Viewer") is
handled by `regress450.ps1 -English`.

## Checks

- `python tools/check_webview_settings.py` - OK (2 controller creators); on `main`'s tree
  (`git archive main src`) - FAILED, G2 for `webhost.cpp` and `webkeeper.cpp` (negative control).
- `python -m unittest tools/test_check_webview_settings.py` - 16 tests OK.
- `python tools/check_encoding.py --strict` - TOTAL: 0 finding(s).
- `.\build.cmd` - BUILD SUCCEEDED (the guard runs in it: OK).
- `saltests` - 288707 checks, 0 failed.

## Review

Review 1 (independent agent, refute-first, 2026-12-04): **no MUST**. It re-ran the probe
(before keeper 2245/2042/2037/2058/2051 ms, SmartScreen 4; after keeper 261/77/65/80/68 ms,
burst 279 then 60-86 ms, rearm 244/86 ms, SmartScreen 0), confirmed the before build is a valid
baseline (`git diff main 9a274c0c -- src` empty) and the guard's negative control on main's tree.

- SHOULD 1 - the guard's `\bCreateCoreWebView2Controller\b` missed `...WithOptions` and the
  composition controller: fixed - `CreateCoreWebView2(?:Composition)?Controller\w*`, two tests
  added (18 tests OK; the previous guard, `NEG_CHECK`, fails the 3 new cases); contract and
  architecture/11 name all four calls; the docstring says G2 checks the file, not each path.
- SHOULD 2 - architecture/11 stated "on for every web view as soon as one controller leaves it
  TRUE" more firmly than measured (the new-first pair run: an old keeper created later did not
  turn it back on): reworded - measured effect, exact rule not known, never rely on an order.
- SHOULD 3 - the regression probes 262 / 408 / 424 / 430 not run: they are lines of the release
  checklist at closing; the maintainer's decision 2 ("above all test...") is a procedure decision
  by step 3.0 and is now marked *not followed (procedure)* in the spec, with what the run did
  instead (plan.md says the same).
- NOTE - decision 1 / Approach B (resolver rule) left out, reason R2: said in the closing report.
- NOTE - a small window between the keeper's controller existing (default TRUE) and
  `ControllerReady` running on the main thread: not observed (burst 10 of 10, rearm); the
  controller options offer no reputation setting, so it cannot be closed earlier. Recorded as a limit.
- NOTE - the CHANGELOG entry is written at closing (it says that 0.4.0 and earlier sent
  SmartScreen requests).
- NOTE - `f3common450.ps1` did not skip the Windows 11 `UAC ... Input Indicator` windows (only
  slowed `Close-Viewers`): fixed; after keeper re-run 264/80/68/94/68 ms, SmartScreen 0, PASS.

Checks after the fixes: `.\build.cmd` BUILD SUCCEEDED (guard OK in it), unit tests 18 OK.
No second review: review 1 had no MUST finding; the changes since are the guard pattern (tests
with a negative control), wording and a probe filter.
