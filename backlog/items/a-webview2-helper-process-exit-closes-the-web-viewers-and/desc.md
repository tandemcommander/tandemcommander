---
title: A WebView2 helper-process exit closes the web viewers and drops the keeper
type: bug
status: in-progress
severity: 4
area: webview
source: manual
who: agent
created: 2026-12-03
updated: 2026-12-15
verified: 2026-12-15 9b9d5d0f
effort: S
feature: 497
related: []
depends-on: []
reason: -
---

# A WebView2 helper-process exit closes the web viewers and drops the keeper

## Problem

The shared WebView2 host and the keeper treat every `ProcessFailed` event the
same, whatever process failed. An open Code Viewer then shows "engine
unavailable" and closes; the Markdown Viewer falls back to its text view; the
keeper disarms, so the next F3 is a cold start again. Microsoft says exits of
the GPU process and of utility processes need no handling (the runtime
restarts them), and such exits are plausible after sleep/resume, docking, an
RDP connect or a display-driver reset. On an affected machine the user would
lose an open viewer for no reason and would keep paying cold starts - one of
the candidate causes of GitHub issue #38 (item `prohlizec-souboru-pomaly`).

## Evidence

By reading at 202f93dc, not reproduced:

- `src/common/webhost/webhost.cpp:483-492`: the viewers' `ProcessFailed`
  handler ignores `ICoreWebView2ProcessFailedEventArgs` and calls
  `cb.OnProcessFailed()`.
- `src/plugins/codeview/viewer.cpp:1195` `OnProcessFailed` ->
  `CViewerWindow::EngineFailed` (`:1148-1153`): message box
  `IDS_ENGINE_UNAVAILABLE`, then `WM_CLOSE`.
- `src/plugins/mdview/viewer.cpp:1547-1548`: `OnProcessFailed` posts
  `WM_APP + 1` (fall back to the text viewer, `:1556`).
- `src/common/webhost/webkeeper.cpp:134-155`: the keeper's `ProcessFailed`
  and `BrowserProcessExited` handlers both post `TC_KEEPER_DIED`, which
  disarms it (`:61-69`) without checking the kind.
- Microsoft, process-related events:
  https://learn.microsoft.com/en-us/microsoft-edge/webview2/concepts/process-related-events
  (`COREWEBVIEW2_PROCESS_FAILED_KIND_GPU_PROCESS_EXITED`, utility process
  exits: no action needed; `RENDER_PROCESS_EXITED` / `UNRESPONSIVE`: reload
  or recreate; `BROWSER_PROCESS_EXITED`: recreate).

## Expected

A GPU-process or utility-process exit leaves an open viewer and the keeper
untouched; a renderer exit reloads the viewer's page instead of closing it;
only a browser-process exit (or a renderer that cannot be reloaded) ends in
"engine unavailable" / disarms the keeper. A probe kills the GPU process of a
running viewer (`msedgewebview2.exe --type=gpu-process` of our tree) and
shows the viewer stays and the keeper stays armed.

## Approach

Read `ICoreWebView2ProcessFailedEventArgs::get_ProcessFailedKind` in both
handlers and pass the kind to `OnProcessFailed` (host callback signature is
internal to `src/common/webhost/`, not plug-in ABI); keeper: disarm only on
browser exit or its own renderer's exit. Measure first: kill the GPU process
on the hidden desktop and record what happens today (negative control).

## Notes

Severity 4: a viewer closes needlessly and warmth is lost; reopening works,
nothing is lost. Whether GPU or utility exits really happen on ordinary
machines often enough to matter is not measured.

## Log

- 2026-12-03 — created (source manual)
- 2026-12-04 — related item prohlizec-souboru-pomaly done in feature 450
- 2026-12-04 — moved to Next position 2
- 2026-12-15 — verified at 9b9d5d0f: reproduced at 9b9d5d0f on the hidden desktop: killing the GPU or a utility process under an open Code/Markdown Viewer shows engine unavailable, closes the viewer and disarms the keeper
- 2026-12-15 — run started, feature 497
