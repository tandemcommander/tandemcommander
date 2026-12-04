---
title: F3 shows an empty viewer window for about 10 s before the content appears
type: bug
status: new
severity: 5
area: webview
source: github#38
who: both
created: 2026-12-03
updated: 2026-12-04
verified: -
effort: M
feature: -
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

## Expected

On a machine whose DNS server does not answer (and with WPAD on), F3 on a
small `.txt` shows the text within about 1 s, cold and warm, in the
installed and the portable edition; a probe measures F3 -> content (the
page's `rendered`), not only F3 -> window; while the engine is starting the
window says so instead of staying empty; the reporter of #38 confirms the
delay is gone (or the cause found on their machine is recorded).

## Approach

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

Severity 5: a function does not work as expected (every view delayed ~10 s,
the window looks broken) but a workaround exists (Alt+F3 always opens the
internal viewer) - one reporter, default settings; GitHub labels: bug.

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
