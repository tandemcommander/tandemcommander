---
title: Markdown Viewer raw HTML link hints may contact servers without consent
type: bug
status: open
severity: 4
area: privacy-security
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: S
feature: -
related: [markdown-viewer-copy-control-may-a-document-make-a-click]
depends-on: []
reason: -
---

# Markdown Viewer raw HTML link hints may contact servers without consent

## Problem

Raw HTML in a Markdown document is passed through except `http-equiv`, so
`<link rel="preconnect">` and `<link rel="dns-prefetch">` reach the page. Chromium runs these hints
at the network layer: no HTTP request reaches `WebResourceRequested`, and CSP does not cover them.
Opening a crafted .md could then send a DNS lookup or a TCP/TLS connection to a host of the
author's choice - an "opened" signal - with no click and no *Load Remote Images*. That would
contradict `PRIVACY.md` ("The viewer is designed to block anything else a document tries to load
from the internet").

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-033 (parts 1 and 3)

Read at 1c165131: `src/plugins/mdview/htmlgen.cpp:668-716` `AppendRawHtml` (only `http-equiv`
renamed), `:745`; `:1026-1027` parser flags (raw HTML on); `src/common/webhost/webhost.cpp:266-269`
`kCspStatic`, `:285-305` `ServeRequest` (the default 403 applies only to real requests);
`PRIVACY.md:484-496`. Chromium's handling of these hints inside WebView2 is not measured. Part 3
(`<iframe srcdoc>` with an entity-encoded refresh) is probably blocked by `frame-src` inherited from
`default-src 'none'` - a negative control, not a finding.

## Expected

Opening a Markdown document causes no network activity at all without the user's consent: raw
`<link>` (and other elements that start connections without a fetch) are neutralised like
`http-equiv`, or the page switches off DNS prefetch, without changing the shared browser arguments
(`architecture/11-webview2-integration.md` §2.2). If the behaviour changes, `PRIVACY.md` in the
same change.

## Notes

Measure before fixing: render `<link rel=preconnect href=https://u1-RAND.example.net>`,
`<link rel=dns-prefetch href=//u2-RAND.example.net>` and the srcdoc iframe on the hidden desktop,
then read `Get-DnsClientCache` or a `pktmon` trace. Raise the severity to 5 if a lookup is seen.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
