# Implementation Plan: F3 shows an empty viewer window for about 10 s before the content appears

**Branch**: `450-prohlizec-souboru-pomaly` | **Date**: 2026-12-04 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/450-prohlizec-souboru-pomaly/spec.md` (backlog item
`prohlizec-souboru-pomaly`, GitHub #38)

## Summary

The engine keeper's hidden WebView2 controller leaves reputation (SmartScreen) checking on, which
the engine applies to every web view of the shared data folder: each Code / Markdown Viewer
navigation then waits on a lookup of its made-up host (cut at 2 s) and sends its address to
Microsoft. The fix moves the setting into one shared function of the WebView2 host,
`TcWebApplyDataFolderSettings()`, called by every controller creator (the viewers' host and the
keeper), with a debug read-back, a build-time guard and the binding contract (architecture/11)
corrected. The resolver rule of the item's Approach B is left out: measured, a changed argument
set breaks the viewers of a concurrently running 0.4.0 (research R2).

Maintainer decisions (spec *Clarifications*; the first binding, the second a procedure decision
the run followed as far as it could - marked *not followed (procedure)* in the spec by step 3.0):

- "Implement the whole fix found on 2026-12-04 in this item, the keeper's reputation checking of
  the related item `the-rendering-engine-keeper-leaves-smartscreen-reputation` included" - the
  keeper's setting is the core of the change (FR-001).
- "The goal is stability: analyse everything again in detail, fix, and above all test - before
  and after the fix, and for regressions of everything the shared WebView2 host serves" - a
  before build is preserved (`build/tandemcommander/Debug_x64_before450`); the new probe runs
  on it and on the fixed build; the regression probes of 081, 262, 408, 424 and 430 run on both
  (262 / 408 / 424 / 430 refused while the maintainer's instance ran - owed to a person);
  the pair test (FR-004) runs before-build + fixed build; a guard with negative controls.

## Technical Context

**Language/Version**: C++20 (MSVC v143), Python 3 for the guard, PowerShell 5.1 for the probes
**Primary Dependencies**: WebView2 SDK 1.0.4078.44 (vendored), Evergreen runtime 158.0.4370.45 on
the measuring machine
**Storage**: none new (the probe backs up and restores the product's registry key)
**Testing**: `tools/test_check_webview_settings.py` (unittest, negative controls); GUI probe
`specs/450-prohlizec-souboru-pomaly/probe/` on the hidden desktop; regression probes of 081, 262,
408, 424, 430; `saltests` (no rule of `src/common` changes, run as the standard check)
**Target Platform**: Windows 11 x64
**Project Type**: desktop application (core + plug-ins), shared code in `src/common/webhost/`
**Performance Goals**: F3 to the page's content request <= 0.5 s with the made-up host's lookup
slowed to >= 5 s, cold and warm, keeper on and off, both viewers (SC-001)
**Constraints**: no change of the browser arguments or environment options (R2); no new UI string;
no plug-in ABI change; `PRIVACY.md` text unchanged (FR-007)
**Scale/Scope**: 2 source files changed (+ the internal header), 1 guard + test, build.cmd hook,
architecture/11

## Constitution Check

| Principle | Check |
|---|---|
| I. Build reproducibility | The guard runs in `build.cmd` like the existing checks; no dependency added. PASS |
| II. Backward compatibility | Settings and registry unchanged; environment options and arguments unchanged, so a 0.4.0 instance can still share the engine (R2, FR-004). PASS |
| III. Incremental modernization | One function moved into a shared helper; no rewrite. PASS |
| IV. Windows commitment | WebView2 / WinAPI only. PASS |
| V. Plugin architecture preservation | No plug-in API change; the shared host stays the one place (architecture/11). PASS |
| VI. UI consistency | No visible UI change except the content appearing sooner. PASS |

Post-design re-check: unchanged, PASS.

## Project Structure

### Documentation (this feature)

```text
specs/450-prohlizec-souboru-pomaly/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md
├── contracts/webhost-datafolder-settings.md
├── probe/          # f3probe450.ps1 (+ run wrappers), f3pair450.ps1, netlog450.py, results
├── fix-log.md
└── tasks.md        # /speckit-tasks
```

### Source Code (repository root)

```text
src/common/webhost/
├── webhost.cpp      # TcWebApplyDataFolderSettings() defined; ApplyControllerReady calls it
├── webenvopts.h     # its declaration (internal, WRL-only)
└── webkeeper.cpp    # CTcWebKeeper::ControllerReady calls it first
tools/
├── check_webview_settings.py        # the guard (new)
└── test_check_webview_settings.py   # its tests (new)
build.cmd                            # runs the guard
architecture/11-webview2-integration.md   # §2.2 measured mismatch, §2.3 folder-wide settings
```

**Structure Decision**: the change stays inside the shared host (`src/common/webhost/`), as
architecture/11 requires for anything every WebView2 consumer must share.

## Complexity Tracking

None.
