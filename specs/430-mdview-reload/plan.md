# Implementation Plan: Markdown Viewer - reload the file (F5, automatic refresh), keep the scroll position

**Branch**: `430-mdview-reload` | **Date**: 2026-11-29 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/430-mdview-reload/spec.md`

## Summary

The Markdown Viewer gets *View > Refresh* (F5), an *Automatic refresh* option (menu item and
Configuration checkbox, one global setting, off by default) that watches the open file and
reloads it 300 ms after the last change (3 retries 300 ms apart for an unreadable file), and every
rebuild of the page keeps the vertical scroll offset. The offset is read and set by a host script
added once to the shared WebView2 host (`CTcWebHost::ExecuteScript` + `OnNavigationCompleted`),
document scripts stay off.

Maintainer decisions followed (all binding, spec *Clarifications*): F5 refresh; the global
*Automatic refresh* option kept in the plug-in's configuration; every reload keeps the scroll
position; the same mechanism for every other rebuild; the shared-host extension under the binding
contract with the Code Viewer unchanged; `scrollY` in pixels clamped to the new height; 300 ms
wait restarted by every notification; 3 retries 300 ms apart before the error; the menu item and
the Configuration checkbox control one setting applied at once to every window; off by default.
Left to the maintainer (§0.4): closing the related item
`markdown-viewer-a-scheme-width-or-view-source-change-shows`.

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: WinAPI; WebView2 SDK 1.0.4078.44 (vendored, only in `src/common/webhost/`)
**Storage**: the plug-in's registry key (`AutoRefresh` REG_DWORD) through `CSalamanderRegistryAbstract`
**Testing**: `saltests` (pure rules), hidden-desktop probe, `tests/mdview_htmlgen_test` unchanged
**Target Platform**: Windows 11 x64
**Project Type**: desktop application plug-in (`mdview.spl`)
**Performance Goals**: automatic reload visible within 1.5 s of the last write (300 ms wait + read + render)
**Constraints**: document scripts off (021); one shared host (081, architecture 11); plug-in ABI untouched
**Scale/Scope**: files up to the existing 20 MB render gate / 64 MB source cap

## Constitution Check

- I Build reproducibility: no new dependency, no new project; one header under `src/common/`. PASS
- II Backward compatibility: the new value defaults off; a missing value keeps the old behaviour;
  existing values unchanged; the Code Viewer unchanged. PASS
- III Incremental: one plug-in plus an additive host API. PASS
- IV Windows: WinAPI only (`ReadDirectoryChangesW`, thread-pool wait). PASS
- V Plug-in architecture: no change of `spl_*.h` or `LAST_VERSION_OF_SALAMANDER`. PASS
- VI UI consistency: menu items in the existing View menu; the dialog stays `DIALOGEX` with
  `DS_SETFONT | DS_FIXEDSYS`, `FONT 8, "MS Shell Dlg"`; strings in free slots of existing bundles
  (084). PASS
- Public claims: no network, `PRIVACY.md` describes plug-in settings generically (*Settings and
  history*: "the settings of each plugin") - a new plug-in setting needs no change. PASS

## Project Structure

```text
src/common/salviewrefresh.h          new - pure rules (R5), header-only
src/common/webhost/webhost.h/.cpp    ExecuteScript, OnNavigationCompleted, last navigation id
src/plugins/mdview/viewer.h/.cpp     Refresh, watch, reload wait, scroll keep, menu, seam
src/plugins/mdview/mdview.h/.cpp     g_autoRefresh, AutoRefresh value, Configuration checkbox, ids
src/plugins/mdview/mdview.rh2        new string / control ids in free slots
src/plugins/mdview/lang/lang.rc2     strings, IDD_CFG checkbox
src/saltests/saltests.cpp            TestViewRefresh430
architecture/11-webview2-integration.md  §2.3 note: host scripts
translations/*/mdview.slt            refreshed (stop-rules §2.13)
specs/430-mdview-reload/probe/       reload430_probe.ps1, feasibility probe
```

**Structure Decision**: the existing plug-in and shared-host layout; no new project.

## Design notes

- **Scroll keep** (data-model.md): `ShowDocument` -> `NavigateKept(fragment)`; READ_THEN_NAVIGATE
  runs `ExecuteScript("window.scrollY")`, then navigates; NAVIGATE navigates at once; at the latest
  `OnNavigationCompleted` a RESTORE runs `ExecuteScript("window.scrollTo(0,<y>)")`. Find: a new
  term with matches navigates with its fragment (no target); a fragment-only *Find Next* at the
  same version stays a direct same-document navigation.
- **Reload**: `ReadSource` shared by open and reload; `Reload(bool automatic)`: on success
  (automatic and text unchanged -> nothing) set the text, keep the modes, `FindIndex = -1`,
  `Regenerate()`; on failure F5 -> the box, automatic -> `ReloadWait.ReadResult(false)`.
- **Watch** (research R3): started/stopped by `UpdateWatch()` at open, at the broadcast, at
  `WM_DESTROY`; the posted message `WM_APP + 2` processes records and re-issues the read.
- **Error box**: `IDS_RELOAD_ERROR` with the path and `GetErrorText`; `ErrorBoxOpen` guard;
  `ReloadWait.BoxClosed()` after it.
- **Probe seam** (Debug only): `TC_MDVIEW_PROBE_SCROLL_LOG` = a file the viewer appends lines to:
  `read <y>`, `navigate <version> <target|->`, `restore <y>`, `after <y>` (read back after the
  restore), `reload ok|same|fail <n>`, `box`.

## Complexity Tracking

None.
