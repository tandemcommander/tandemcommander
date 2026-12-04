---
title: F3 shows an empty viewer window for about 10 s before the content appears
type: bug
status: in-progress
severity: 6
area: webview
source: github#38
who: both
created: 2026-12-03
updated: 2026-12-04
verified: 2026-12-04 4e4ebfa9
effort: M
feature: 450
related: [the-rendering-engine-keeper-leaves-smartscreen-reputation, a-webview2-helper-process-exit-closes-the-web-viewers-and, onscreen-pass-081-mdview-shared-host]
depends-on: []
reason: -
---

# F3 shows an empty viewer window for about 10 s before the content appears

## Problem

A user reports that viewing any file with F3 opens an empty window and the
content appears only after about 10 seconds, even for files of a few bytes.
The maintainer cannot reproduce it. In the default configuration F3 on most
text files (`.txt`, `.log`, `.ini`, `.json`, `.xml`, `.bat`, source code -
about 1,500 extensions) opens the Code Viewer plug-in, which renders through
WebView2 (`.md` goes to the Markdown Viewer, same shared host). The viewer
window is shown before the rendering engine exists and stays an empty,
scheme-coloured surface until the page has painted; nothing tells the user
what is happening. Nothing in our code waits, retries or times out on the
path from F3 to content, so the ~10 s is spent inside the WebView2 runtime or
Windows - but our design (a made-up host name, the empty window, the keeper's
handling) decides that the user pays it and sees nothing meanwhile.

## Evidence

GitHub issue #38: https://github.com/tandemcommander/tandemcommander/issues/38
(opened 2026-12-03 by `egroups`, label `bug`, no version given; most likely
0.4.0, published 2026-11-26 as Latest). Original Czech text in `issue.md`.
Analysis of 2026-12-03 by four independent read-only agents (core F3 path,
WebView2 host, release history, environment / web research); all `file:line`
at 202f93dc, by reading - **not reproduced**.

**The F3 path (verified by reading)**

- `src/mainwnd1.cpp:409-431`: built-in viewer masks - F3 `*.rpm` -> TAR,
  `*.*` -> internal viewer last; Alt+F3 only `*.*` -> internal viewer.
  Plug-in rows go to the top of the F3 list (`src/plugins1.cpp:756-772`);
  `ViewFileInt` (`src/fileswn5.cpp:1065-1095`) takes the first matching row,
  asking the plug-in's `CanViewFile` first.
- `src/plugins/codeview/langmap.cpp:1990`: Code Viewer claims `"*.txt;*.log"`
  (PLAINTEXT row) among ~49 rows; `CvCanView` (`intake.cpp:104-118`) reads
  8 KB and declines binaries, which fall through to the internal viewer.
- `src/plugins/codeview/viewer.cpp:228` `ViewFile` (main thread): runtime
  check, arms the keeper at `:267-274` (`g_keepReady`, default TRUE,
  `config.cpp:34`), starts the viewer thread and waits only for the window
  (`:302`, `WaitForSingleObject(..., INFINITE)`).
- `viewer.cpp:170-177`: the window is created, `ShowWindow` + `UpdateWindow`
  before the engine starts; `OpenFile` reads the file (`:200`, `:489-493`).
  The body is the scheme background brush until content arrives
  (`viewer.cpp:1206-1210`, `:1249-1261`; `webhost.cpp:606`).
- `src/common/webhost/webhost.cpp:661` `CreateCoreWebView2EnvironmentWithOptions`
  -> controller (`:675`) -> settings and visible surface (`:599-613`) ->
  `OnReady` navigates to `https://codeview.invalid/viewer.html?v=N`
  (`viewer.cpp:1189-1193`; host name `codeview/webglue.cpp:76`,
  `mdview/webglue.cpp:85` uses `mdview.invalid`). Every request is answered
  in-process by `WebResourceRequested` with filter `*` (`webhost.cpp:425-452`,
  default-deny `:240-277`).
- Page: `web/viewer.js` posts `ready` (`:844`), host answers `init`
  (`viewer.cpp:1104-1107`), the page fetches `text` and paints plain text
  (`viewer.js:389-416`) before highlighting; it posts
  `rendered` with `firstPaintMs` (`viewer.js:413`), which the host parses
  (`webglue.cpp:488`) and ignores.
- No `SetTimer`, `Sleep`, retry or timeout in `src/common/webhost/`, codeview
  or mdview open paths; failures show "engine unavailable" at once
  (`viewer.cpp:1148-1153`, `:1194-1195`). The internal viewer
  (`src/viewer2.cpp:226-311`) has no wait either. Plug-in loading
  (`plugins1.cpp:2262ff`, `InitDLL`) is once per session and before the
  window exists - would delay the window, not leave it empty.
- Core ~10 s constants exist only off this path (`mainwnd3.cpp:1772`,
  `pack3.cpp:1776`, `portstore.cpp:546`, `upddlg.cpp`).

**History (verified)**: no change between v0.2.0 and HEAD adds a wait on the
F3 path. `TcWebBrowserArguments()` (`webhost.cpp:100-104`) unchanged since
085. Candidates in 0.4.0, both low-medium and not shown to cause this: 424
(per-monitor DPI environments - a mixed-awareness data folder makes the
keeper's controller fail silently, `0x8007139F`, 424 fix-log 120-130; no
424 probe re-checks the keeper staying warm) and 428 (portable: the WebView2
data folder is a per-session folder in `%TEMP%`, deleted at exit,
`portstore.cpp:1057`, so each session's first F3 builds a fresh profile,
27 MB / 373 files per 428 fix-log line 8).

**Never measured**: 081's "cold 106 ms / warm 95 ms"
(`specs/081-mdview-shared-webhost/fix-log.md:269`) times F3 to the window
appearing (`probe/mdview_probe.ps1:217-222`), not to content; the F3 ->
content table of `specs/065-mdview-instant-render/baseline.md` was never
filled; Release builds have no trace output. The empty "blank stage" on a
cold start is already described in `specs/065-mdview-instant-render/research.md`
R1.

**Candidate causes, most likely first** (environmental; why the maintainer
cannot reproduce):

1. **DNS lookup of the made-up host `codeview.invalid` / `mdview.invalid`.**
   WebView2 still resolves the host name of a navigation even when
   `WebResourceRequested` answers every request - acknowledged by Microsoft,
   no fix planned: https://github.com/MicrosoftEdge/WebView2Feedback/issues/2381
   (measured ~2 s with an app host name, also `.invalid`/`.test`; a
   `.localhost` name dropped it to 11-79 ms). With a DNS server that does not
   answer (VPN, corporate DNS, Pi-hole or an antivirus "web shield", an
   unreachable second DNS server) the Windows DNS client retries for about
   10 s (KB 2834226). Paid on every page load = every F3, warm keeper or
   not. On the maintainer's machine `GetHostAddresses("codeview.invalid")`
   fails in 12 ms, `mdview.invalid` in 1 ms. The 10 s link is inference.
2. **Proxy auto-detection (WPAD) or a PAC script** before the intercepted
   navigation: https://github.com/MicrosoftEdge/WebView2Feedback/issues/1818
   (15-20 s first navigation, traced to WPAD). `TcWebBrowserArguments()` has
   no `--no-proxy-server`.
3. **Slow start of `msedgewebview2.exe` processes** under antivirus / EDR /
   Smart App Control / WDAC, slow disk, first start after a runtime update.
   Every F3 starts a new renderer process even with the keeper warm. Microsoft:
   https://learn.microsoft.com/en-us/deployedge/webview2-security-tools
   ("slow startup", "transient white screen").
4. **Keeper off or lost, so every F3 is a cold start**: option unticked, or
   the keeper disarms on **any** `ProcessFailed` (GPU / utility process exit,
   e.g. after sleep/resume, docking, RDP) - see the related item about
   `ProcessFailedKind`; a failed arm is silent (`webkeeper.cpp:221-254`).
5. **GPU process hang at start-up** (VM, DisplayLink, RDP, bad driver):
   Chromium's GPU watchdog falls back after about 10 s. Speculation.
6. Lower: first use of fonts with a stopped Font Cache service, accessibility
   / UI Automation clients, a file-system filter delaying `CreateFile` (that
   would also hit Alt+F3).

**The reporter's answers (2026-12-04)** to the maintainer's questions of
2026-12-03 (both comments verbatim in `issue.md`):

| Question | Answer | What it means |
|---|---|---|
| version, edition | 0.4.0 x64, installed | 428's per-session portable profile in `%TEMP%` is ruled out |
| Alt+F3 on the same file | content appears at once | file reading, plug-in loading and the internal viewer are fine; the delay is on the Code Viewer / WebView2 path - **confirmed** |
| first F3 or every one | every time, any file, any time | not a cold start only: paid per view, with the keeper warm or not (causes 1, 3, 4 and reputation checking; a first-start-only cause such as building the profile is ruled out) |
| `ping codeview.invalid` time | not understood ("of course ping tries something that does not exist") | open - the question must ask for the **time** until "could not find host", not the outcome |
| airplane mode | not done yet ("later") | open - the test that separates DNS (fast offline) from process start (still slow offline) |
| environment | Windows 10 x64 on a physical PC, no VM; local network; ESET Endpoint Security at work, "the same at home on the home PC" | cause 5 (VM / RDP GPU) much weaker; ESET is the common factor; the maintainer tests on Windows 11 |

Reading of 2026-12-04 (inference, not measured):

- **ESET slowing every `msedgewebview2.exe` start** (cause 3) is now the
  most likely: every F3 starts a new renderer process even with the keeper
  warm, and ESET (HIPS, exploit blocker for browsers, advanced memory
  scanner) may inspect each start. That ESET costs ~10 s is not shown.
- **DNS** (cause 1) weakens **if** "the same at home" means the delay also
  happens at home - a second network with another DNS server is unlikely
  to stall the same way. The sentence may only say that ESET runs at home
  too; to be asked.
- **Reputation checking** (related item
  `the-rendering-engine-keeper-leaves-smartscreen-reputation`) fits too:
  checked per navigation; if the keeper turns it back on and ESET's HTTPS
  filtering delays the SmartScreen request, every F3 waits. Speculation.
- **Keeper lost** (cause 4) would make every F3 a cold start, slower still
  under ESET; told apart by WebView2 processes staying in Task Manager
  after the viewer is closed.
- If ESET's process inspection is the cause, neither a resolver rule nor a
  `.localhost` host name helps; only avoiding the per-view process start
  does (Approach 6).

The maintainer then reported (2026-12-04) that his own machine runs ESET
too and F3 is fast - measured: ESET Endpoint Security 13.1.2036, active.
ESET as such is therefore not the cause (at most a different policy).

**Measured 2026-12-04 - the identified cause** (Release build, WebView2
158.0.4370.45, hidden desktop, own user data folder, net-logs; runs, scripts
and outputs in `evidence/`, summary `evidence/README.md`):

1. **Reputation checking is on for every view.** The viewers set
   `IsReputationCheckingRequired(FALSE)` (`src/common/webhost/webhost.cpp:354-356`
   at ea1819a3), the keeper's hidden controller sets no settings
   (`src/common/webhost/webkeeper.cpp`, `CTcWebKeeper::ControllerReady`);
   Microsoft: the setting applies if it is TRUE for **any** web view of the
   user data folder. Measured: with the keeper armed, F3 sends
   `POST https://nav-edge.smartscreen.microsoft.com/api/browser/edge/navigate/3`
   (views 1 and 2; view 3 cached); with `KeepReady=0` no SmartScreen request
   at all.
2. **SmartScreen makes the navigation wait for DNS.** With reputation on,
   each navigation starts a non-speculative host resolution of
   `codeview.invalid:443` and the page's resources are served only after it
   ends - with the lookup slowed to 7.3 s (a `.local` name via
   `--host-resolver-rules`), content appeared at **+2.01 s on 3 of 3 views**
   (the resolution is cut at 2.00 s); with the keeper off, at **+57 ms** with
   the same slow lookup. On a machine whose DNS answers slowly or not at all
   for `codeview.invalid`, every F3 waits (the reporter: "every time").
   WebView2Feedback #2381 saw the same ~2 s and that turning reputation
   checking off removed it.
3. **Ruled out by measurement**: proxy auto-detection / PAC (a PAC fetch
   hanging 21 s did not delay the content: +34 ms), the SmartScreen response
   itself (hung 15 s, content at once), the speculative preconnect lookups.
4. **Confirmed**: every F3 starts a new renderer process (PIDs), the
   keeper's renderer stays; `--host-resolver-rules="MAP codeview.invalid ~NOTFOUND"`
   removes the real DNS work (0 ms) and the content is still served.
5. **Not explained**: the measured cut is 2 s, the reporter estimates "maybe
   10 s"; the rest may be an estimate or another per-view cost on his
   machine (Windows 10 is not a supported platform of 0.4.0 - release notes:
   "Windows 11 or newer").
6. **Public claim false**: `PRIVACY.md` says the program turns SmartScreen
   checks off for the viewers' engine; the requests above go to Microsoft
   with the viewer's URL. Same defect as the related item
   `the-rendering-engine-keeper-leaves-smartscreen-reputation` (now measured).

Independent read-only audits of 2026-12-04 (C++ path, web page, web
research): no timer, retry, timeout or synchronous external wait in our own
code between the window and the content; the page has no web font, no
external request, no handshake retry; `firstPaintMs` of `rendered` is parsed
but ignored (`webglue.cpp:488`, `viewer.cpp:1099-1146`); Release builds have no
trace (`TRACE_ENABLE` only in `sal_debug.props`). Next file in the same window
(Ctrl+PgDn) does not navigate (`viewer.cpp:513-516`, `SendInit`).

## Expected

No web view the product creates (Code Viewer, Markdown Viewer, the keeper)
has reputation checking on: viewing a file sends no request to SmartScreen
and never waits on DNS for the made-up host. With the host's lookup slowed
to several seconds (the `evidence/` method), F3 on a small `.txt` and `.md`
shows the content within about 0.5 s, every view, cold and warm, in the
installed and the portable edition; a probe measures F3 -> content (the
page's `rendered`), not only F3 -> window, and the net-log shows no
SmartScreen request; everything that worked before still works (zoom,
schemes, find, next/previous file, Markdown links, keeper crash recovery);
`PRIVACY.md` is true; the reporter of #38 confirms the delay is gone (or the
remaining cause on their machine is recorded).

## Decisions

- Implement the whole fix found on 2026-12-04 in this item, the keeper's reputation checking of the related item `the-rendering-engine-keeper-leaves-smartscreen-reputation` included - the measured cause of #38 is that defect (2026-12-04)
- The goal is stability: analyse everything again in detail, fix, and above all test - before and after the fix, and for regressions of everything the shared WebView2 host serves (2026-12-04)

## Approach

**Plan of 2026-12-04 (after the measurement):**

A. **The cause**: reputation checking off on every controller the product
   creates - one shared settings helper in `src/common/webhost/` used by the
   viewers' host and the keeper, so they cannot drift apart again (contract
   `architecture/11-webview2-integration.md`); also check runtimes without
   `ICoreWebView2Settings8` (what happens, what `PRIVACY.md` must say).
B. **Defence in depth** (measured to remove the DNS work): a resolver rule
   for the made-up hosts (`codeview.invalid`, `mdview.invalid`) in the one
   `TcWebBrowserArguments()` - a coordinated change under contract §2.2;
   verify it does not change the origin, the content policy or the
   interception, and what happens when another app's browser process with
   other arguments already owns the user data folder (arguments apply only
   at the browser's start).
C. **Tests first and last**: a reproduction probe (the `evidence/` method:
   slowed lookup via `--host-resolver-rules` to a slow `.local` name, net-log
   through `WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS`, own user data folder)
   that fails before the fix and passes after; F3 -> `rendered` timing; the
   081 probe's scenarios for regressions; `saltests` for any pure rule.
D. Diagnostics for the next report (phase timings, `rendered.firstPaintMs`)
   and the perceived-latency steps below are optional - only if they add no
   risk to stability (the maintainer's goal).

Earlier notes (before the measurement):

1. **Measure first**: reproduce in a VM or on the hidden desktop with the
   adapter's DNS pointed at an address that never answers -
   `ping codeview.invalid` should take ~10 s and F3 should show the empty
   window. Extend 081's probe to time F3 -> `rendered` cold and warm. Log
   the phases (ViewFile, environment ready, controller ready, navigation
   completed, `rendered.firstPaintMs`) also in Release (a log file or a
   status line), so the next report can be diagnosed.
2. **Fix the cause** (pick by measurement):
   - add `--no-proxy-server` and a resolver rule such as
     `--host-resolver-rules="MAP *.invalid ~NOTFOUND"` to the one
     `TcWebBrowserArguments()` - one place, origin unchanged; whether the
     rule really removes the wait must be measured; or
   - rename the hosts to `codeview.localhost` / `mdview.localhost` (the fix
     measured in WebView2Feedback #2381) - changes the origin: review the
     binding contract `architecture/11-webview2-integration.md`, the content
     policy, `.localhost` as a secure context, and that the `*` filter with
     default-deny still answers everything.
   A browser-argument change is a coordinated change under contract §2.2;
   review `PRIVACY.md` in the same change.
3. **Perceived latency**: paint "Starting the rendering engine..." in the
   body until the page reports `rendered`; optionally fall back to the
   built-in viewer after N seconds (`CvRequestBuiltinViewer`,
   `codeview.cpp:101`, already exists).
4. Arming the keeper before the first F3 (idle after start-up) contradicts
   065 FR-001 (nothing before the first view) - only with the maintainer's
   decision.
5. **Independent of the cause** (proposed 2026-12-04, can be done before the
   reporter's tests): the fallback to the built-in viewer after N seconds
   without `rendered` (step 3) - the user never waits longer than N; the
   "Starting the rendering engine..." text (step 3); the phase log in
   Release (step 1) so the next report is diagnosed from a log, not from
   another round of questions; reputation checking off in the keeper (the
   related item).
6. **Spare controller** (proposed 2026-12-04; the only fix if ESET's
   inspection of each process start is the cause): the keeper also holds a
   hidden, already navigated viewer controller with its renderer started;
   F3 adopts it (`put_ParentWindow` to the viewer window) and starts a new
   spare in the background. Hides both the DNS wait and the process start
   except on the first F3. Created only after the first view, so 065 FR-001
   holds. Larger change: measure first; review the binding contract
   `architecture/11-webview2-integration.md` and the memory cost of the
   spare.
7. **Which fix**, after the reporter's tests: fast offline -> DNS / proxy
   (step 2); slow offline and fast with ESET paused -> ESET (step 6, and a
   note for ESET users: an exclusion for `msedgewebview2.exe`); slow in both
   -> keeper or another cause (phase log first).

## Notes

Severity 6 (raised 2026-12-04 from 5): a function does not work as expected
(every view waits on DNS, the window looks broken) and a public privacy
claim is false (SmartScreen requests), but a workaround exists (Alt+F3) and
nothing is lost - one reporter, default settings; GitHub labels: bug.

Reply draft for #38 (2026-12-04, not sent): thanks; the answers led to a
defect - the Code Viewer waits before showing the content until Windows
resolves the internal name `codeview.invalid`, which is slow on some
networks; a fix is coming; two quick checks: (1) after a file is shown,
Ctrl+PgDn to the next file - immediate? (2) in PowerShell
`Measure-Command { Resolve-DnsName codeview.invalid -ErrorAction SilentlyContinue }`,
the TotalSeconds value; meanwhile Alt+F3; 0.4.0 officially supports
Windows 11.

Next questions for the reporter (2026-12-04, not sent): does the delay
also happen on the home PC, or does ESET only run there too; the airplane
mode test (pending); on the home PC, pause ESET protection (tray icon ->
pause protection), restart the program, press F3 - fast or not; `ping
codeview.invalid` asked again as "how many seconds until the message
appears (measure it, e.g. with a stopwatch) - that the host is not found
is expected"; do "Microsoft Edge WebView2" processes stay in Task Manager
after the viewer is closed; optionally (home, administrator) the hosts
file line below - fast then = DNS. Meanwhile advise Alt+F3.

First questions for the reporter (sent 2026-12-03, `reply.md`): version and
edition (installed / portable); is Alt+F3 on the same file also slow; only
the first F3 after start or every one; how long `ping codeview.invalid`
takes to answer "could not find host" (over 1 s supports cause 1); does it
go away in airplane mode after restarting the program; do "Microsoft Edge
WebView2" processes stay in Task Manager after the viewer is closed; which
antivirus, VM / RDP, WebView2 Runtime version. A network log without a
rebuild: set `WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS` to
`--log-net-log=%TEMP%\tc-netlog.json` plus the product's own flags (not
verified whether the variable appends to or replaces the options value),
start the program from that prompt, press F3 once; the same way
`--disable-gpu` tests cause 5. Workaround for cause 1 (confirmed in #2381):
`127.0.0.1 codeview.invalid` and `127.0.0.1 mdview.invalid` in the hosts
file.

Person part (`who: both`): the reporter's confirmation; a reproduction with
a non-answering DNS server needs a VM or a network change on a machine.
Related findings of the same analysis are separate items (keeper
reputation checking, `ProcessFailed` handling).

## Log

- 2026-12-03 — created (source github#38)
- 2026-12-03 — fields set from the issue text and labels
- 2026-12-03 — related: the two side findings of the 2026-12-03 analysis
- 2026-12-04 — extended: the reporter's answers of 2026-12-04 (Alt+F3 fast, every F3 slow, Windows 10, ESET at work and home), causes re-read, Approach 5-7 (cause-independent steps, spare controller, choosing the fix), next questions; reply of 2026-12-03 marked sent, comments added to issue.md
- 2026-12-04 — maintainer decisions 2026-12-04: whole fix in this item; goal stability, test above all
- 2026-12-04 — measured 2026-12-04: the keeper turns SmartScreen on, every view waits on DNS for the made-up host (evidence/); severity 5 -> 6
- 2026-12-04 — moved to Next position 1
- 2026-12-04 — verified at 4e4ebfa9: still present at 4e4ebfa9 (Release build of HEAD sources): with the made-up host slowed, content +2.01 s on 3/3 views and SmartScreen POSTs with the keeper armed; +57 ms without the keeper (evidence/README.md)
- 2026-12-04 — run started, feature 450
