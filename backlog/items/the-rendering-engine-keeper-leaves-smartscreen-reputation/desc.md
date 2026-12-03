---
title: The rendering-engine keeper leaves SmartScreen reputation checking on
type: bug
status: new
severity: 4
area: webview
source: manual
who: agent
created: 2026-12-03
updated: 2026-12-03
verified: -
effort: S
feature: -
related: [prohlizec-souboru-pomaly]
depends-on: []
reason: -
---

# The rendering-engine keeper leaves SmartScreen reputation checking on

## Problem

The Code Viewer and the Markdown Viewer switch WebView2's SmartScreen
reputation checking off for their own web views, but the hidden controller of
the keeper ("Keep the rendering engine ready", on by default) sets no
settings at all. Microsoft documents that reputation checking applies to
every web view of a user data folder if it is required for **any** of them,
and that the default is on. If that applies here, the viewers would make
SmartScreen requests to Microsoft (and could wait on a slow or blocked
SmartScreen endpoint) although `PRIVACY.md` says the program turns SmartScreen
checks off.

## Evidence

By reading at 202f93dc, not measured:

- `src/common/webhost/webhost.cpp:354-356`: the viewers' settings call
  `ICoreWebView2Settings8::put_IsReputationCheckingRequired(FALSE)`.
- `src/common/webhost/webkeeper.cpp:122-171` `CTcWebKeeper::ControllerReady`:
  only `put_IsVisible(FALSE)`, `ProcessFailed` / `BrowserProcessExited`
  handlers, `MemoryUsageTargetLevel` and `TrySuspend` - no settings.
- Microsoft reference `ICoreWebView2Settings8::IsReputationCheckingRequired`:
  https://learn.microsoft.com/en-us/microsoft-edge/webview2/reference/win32/icorewebview2settings8
  ("if ... true for any CoreWebView2 using the same user data folder";
  default true; applied "when navigating" - the keeper never navigates, so
  whether it matters is open).
- One commenter in https://github.com/MicrosoftEdge/WebView2Feedback/issues/2381
  reported that turning reputation checking off removed a navigation delay.
- Public claim: `PRIVACY.md:416-417` ("turns off ... SmartScreen checks").
- Found during the analysis of GitHub issue #38 (item
  `prohlizec-souboru-pomaly`).

## Expected

Every web view the product creates, the keeper's included, has reputation
checking off on runtimes that offer the setting; a probe or network capture
shows no SmartScreen request when a `.txt` is viewed with the keeper armed;
`PRIVACY.md` stays true.

## Approach

Measure first: with the keeper armed, capture the network (or a WebView2 net
log via `WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS=--log-net-log=...`) while F3
opens a `.txt`, and look for SmartScreen endpoints. Then apply the same
`IsReputationCheckingRequired(FALSE)` in `ControllerReady` - ideally through
one shared settings helper so the keeper and the viewers cannot drift apart
again (contract `architecture/11-webview2-integration.md`).

## Notes

Severity 4 (lower value while unverified): if confirmed, a public privacy
claim is false and navigations may wait on the network; nothing is lost.
Also check whether runtimes older than `ICoreWebView2Settings8` (no setting
at all) need a mention in `PRIVACY.md`.

## Log

- 2026-12-03 — created (source manual)
