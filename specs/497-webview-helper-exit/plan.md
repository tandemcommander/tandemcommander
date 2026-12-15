# Implementation Plan: a WebView2 helper-process exit no longer closes the web viewers or drops the keeper

**Branch**: `497-webview-helper-exit` | **Date**: 2026-12-15 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/497-webview-helper-exit/spec.md`

## Summary

The shared WebView2 host (`src/common/webhost/webhost.cpp`) and the keeper (`webkeeper.cpp`) handle
every `ProcessFailed` event as the death of the engine. Now both read
`ICoreWebView2ProcessFailedEventArgs::get_ProcessFailedKind` and ask a pure rule
(`src/common/salwebprocfail.h`) what to do:

- viewer page: GPU / utility / sandbox-helper / PPAPI / unknown-process exits → **ignore**; main-frame
  renderer exit, unresponsive renderer, sub-frame renderer exit → **reload** the page (host calls
  `ICoreWebView2::Reload`, at most 2 in a row - a failure less than 60 s after the previous one continues the row - then **fail**); browser exit, an unreadable kind
  or a kind newer than this build → **fail** (the viewer's existing `OnProcessFailed`: box + close);
- keeper: browser exit (either event), its own renderer's exit, an unreadable or unknown kind →
  **disarm**; everything else → **stay armed**.

After a reload the host calls a new optional callback `OnPageReloading`: the Code Viewer clears
`PageReady` (the reloaded page posts `ready` again, which re-sends the init), the Markdown Viewer
resets its scroll-keep sequence (`CSalScrollKeep::Reset`) so a read cut off by the dead renderer can
never leave it stuck.

Maintainer decisions followed: none (the item has none). Autonomous choices are in the spec's
*Clarifications* (host reloads; unresponsive = reload; limit 2 in a row, a row ends after 60 s without a failure; no notice; no kept offset).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143, WinAPI, WebView2 SDK vendored
(`src/common/dep/webview2/include/WebView2.h`)
**Primary Dependencies**: WebView2 (Evergreen runtime); nothing new
**Storage**: none (nothing stored, no setting)
**Testing**: `saltests` (pure rule), hidden-desktop probe `probe/wvfail_probe.ps1`
(+ `run_wvfail.cmd`), regression: the 081 probe `mdview_probe.ps1` (keeper-crash, keeper-warm)
**Target Platform**: Windows 11 x64
**Project Type**: desktop application + plug-ins (codeview, mdview)
**Performance Goals**: no change to the view path; the rule is a few comparisons
**Constraints**: plug-in ABI untouched (`CTcWebHost::Callbacks` is internal to the plug-ins that
compile `src/common/webhost/`); architecture 11 binding contract (host code only in
`src/common/webhost/`); no UI string; `PRIVACY.md` untouched (no network, nothing stored)
**Scale/Scope**: 1 new header, 2 shared sources, 2 plug-in glue sites, saltests, probe

## Constitution Check

| Principle | Check |
|---|---|
| I. Build reproducibility | no new dependency; vendored SDK only |
| II. Backward compatibility | behaviour kept for browser exit and for every unknown kind; plug-in ABI untouched (interface 111 unchanged) |
| III. Incremental modernization | a small change at the existing handlers; the rule is a pure header with tests |
| IV. Windows commitment | WinAPI / WebView2 only |
| V. Plug-in architecture | the change is in the shared host every WebView2 plug-in compiles; no `spl_*.h` change |
| VI. UI consistency | no new UI; the existing box stays for the real failure |

Gate: PASS (pre-design and post-design).

## Project Structure

### Documentation (this feature)

```text
specs/497-webview-helper-exit/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md, tasks.md
├── contracts/webhost-process-failed.md
├── checklists/requirements.md
├── fix-log.md, closing-report.md
└── probe/ (wvfail_probe.ps1, run_wvfail.cmd, result_*.txt)
```

### Source Code (repository root)

```text
src/common/salwebprocfail.h           NEW  pure rule: kind (+ reload budget) -> action
src/common/webhost/webhost.h          OnPageReloading callback (optional)
src/common/webhost/webhost.cpp        ProcessFailed: kind -> ignore / Reload() / OnProcessFailed
src/common/webhost/webkeeper.cpp      ProcessFailed: kind -> stay armed / TC_KEEPER_DIED
src/plugins/codeview/viewer.cpp       OnPageReloading: PageReady = FALSE
src/plugins/mdview/viewer.cpp         OnPageReloading: ScrollKeep.Reset()
src/saltests/saltests.cpp             TestWebProcFail497
architecture/11-webview2-integration.md   keeper bullet: re-arm only after a fatal kind; host rule
```

**Structure Decision**: the existing layout; the rule header sits next to the other pure rules in
`src/common/` (included by `webhost.cpp`, `webkeeper.cpp` and `saltests.cpp`).

## Complexity Tracking

None.
