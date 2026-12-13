---
title: WebView2 host hardening: worker CSP, exact document match, lockdown in Release
type: improvement
status: open
severity: 3
area: webview
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# WebView2 host hardening: worker CSP, exact document match, lockdown in Release

## Problem

The shared host sends its Content-Security-Policy only with the document, so Code Viewer's dedicated
worker (`worker.js`) runs without one: under CSP3 a dedicated worker does not inherit the page's
policy. The navigation gate accepts any address that starts with the document address
(`doc.html/x`, `doc.htmlx`), which leaves a blank page. The lockdown settings are read back only in
Debug builds; Release ignores a failed `put_`. No concrete exploit: the worker runs bundled code and
its requests are intercepted; Markdown Viewer's CSP blocks scripts independently.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-050

Verified at 1c165131 by reading: `src/common/webhost/webhost.cpp:262-270` (the CSPs), `:291-296`
(CSP only for the document path), `:318-341` `AssertLockdown` (`#ifdef _DEBUG`), `:343-371` (`put_`
results unchecked), `:404` (`rfind(baseUrl, 0)` prefix match); `src/plugins/codeview/webglue.cpp:102-114`
(assets served without a CSP header). `FrameNavigationStarting` is not needed while
`default-src 'none'` covers frames; an external drop is already cancelled by the navigation gate.

## Expected

Every scripted response (document and worker) carries the policy; `X-Content-Type-Options: nosniff`
on every answer; the gate accepts only the document address (plus query or fragment); a failed
`put_` of the script or web-message setting fails the view closed in Release; optionally
`put_AllowExternalDrop(FALSE)`.

## Notes

Defence in depth only. A change to the shared host: reviewed against both consumers
(`architecture/11-webview2-integration.md` §2.5); `tools/check_webview_settings.py` stays green.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
