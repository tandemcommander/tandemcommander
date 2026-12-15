---
title: A renderer reload during a Markdown rebuild opens the page at the top once
type: bug
status: new
severity: 2
area: webview
source: review:497
who: agent
created: 2026-12-15
updated: 2026-12-15
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# A renderer reload during a Markdown rebuild opens the page at the top once

## Problem

Since feature 497 the shared WebView2 host reloads a viewer's page after its renderer failed. When
the renderer dies while a newer navigation of the Markdown Viewer is still in flight (a rebuild:
scheme, View Source, Automatic Refresh, a find), `ICoreWebView2::Reload()` reloads the address that
was shown, not the newest one. That completion is then not the "latest" (feature 430's rule), so
the viewer's scroll-keep sequence stays at "no page shown" and its next rebuild opens at the top
once. The content is current (the document is served by path, the version query is ignored); only
the kept scroll offset is lost once. Also: when the host has nothing to reload (the renderer died
before any navigation was asked for), the reload budget still counts one reload - no visible
effect.

## Evidence

At 403f8457 (branch `497-webview-helper-exit`), by reading - review 3 of feature 497, NOTE 1 and 2:

- `src/common/webhost/webhost.cpp:576-602` (the `ProcessFailed` handler, `SWPF_RELOAD`): reloads with
  `sender->Reload()` whenever the view shows its document (`get_Source` starts with `baseUrl`),
  else navigates to `lastNavigateUrl`.
- `src/common/webhost/webhost.cpp` `NavigationCompleted` handler: `latest` only when the completed
  address equals `lastNavigateUrl` (feature 430).
- `src/plugins/mdview/viewer.cpp` `cb.OnPageReloading` → `ScrollKeep.Reset()`;
  `src/common/salviewrefresh.h` `CSalScrollKeep::NavigationCompleted` sets `PageShown` only for the
  latest completion.
- `src/common/salwebprocfail.h` `SalWebViewerProcFailDecide` counts the reload before the host knows
  whether there is anything to reload (`webhost.cpp:586-590`).
- Not reproduced: the probe `specs/497-webview-helper-exit/probe/wvfail_probe.ps1` cannot time a
  kill inside a navigation of a few milliseconds.

## Expected

A renderer reload after a failure during a rebuild shows the newest page and keeps the scroll
behaviour of feature 430 for the next rebuild; the "nothing to reload" case does not use up a
reload of the budget.

## Approach

Review 3's suggestion: navigate to `lastNavigateUrl` whenever there is one (it is always the newest
address the plugin asked for) and `Reload()` only when there is none; let the host undo the budget's
count (or decide after the check) on the "nothing to reload" path. Re-run the 497 probe and the 430
probe (`specs/430-mdview-reload/probe`).

## Notes

Severity 2: one rebuild opens at the top once after a renderer crash that hit a navigation in
flight; nothing is lost. Left out of feature 497 by the rule for low-severity review rounds (the
third review had only severity 1-3 findings).

## Log

- 2026-12-15 — created (source review:497)
