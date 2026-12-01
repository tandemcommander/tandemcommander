# Implementation Plan: View Bitmap from Clipboard (Ctrl+Shift+B) shows the clipboard's picture in PictView again

**Branch**: `440-clipboard-bitmap-pictview` | **Date**: 2026-12-01 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/440-clipboard-bitmap-pictview/spec.md`

## Summary

Ctrl+Shift+B (PictView's *View Bitmap from Clipboard*) and the viewer's *Paste* both end in
`CRendererWindow` `CMD_PASTE` (`src/plugins/pictview/render1.cpp`), which calls the engine table's
`PVLoadFromClipboard`. Since feature 006 the WIC engine fills that slot with the graceful stub
`WicLoadFromClipboard` (always `PVC_UNSUP_FILE_TYPE`), and `CMD_PASTE` ignores the failure: an
empty window, no message.

Approach: `CMD_PASTE` reads the clipboard itself and takes the path Screen Capture and Scan already
take - `OpenFile(<Clipboard>, -1, hBmp)`, which attaches a device bitmap through the engine's
`PVOF_ATTACH_TO_HANDLE` (`AttachBitmap`, pixels copied with `GetDIBits`). New helper
`CRendererWindow::PasteFromClipboard()`:

1. `OpenClipboard(HWindow)` with a few short retries (another program may hold it);
2. `GetClipboardData(CF_BITMAP)` (Windows synthesizes it from `CF_DIB` / `CF_DIBV5`);
3. `CopyImage` of that bitmap (the clipboard keeps its own - `OpenFile` deletes the bitmap it is
   given), `CloseClipboard`;
4. `EnumFilesSourceUID = -1`; `OpenFile(LoadStr(IDS_CLIPBOARD_TITLE), -1, copy)`; enablers and
   toolbar updated as after a capture.

A failure before `OpenFile` (clipboard busy, no bitmap any more, copy failed) shows the viewer's
existing "Could not open file %s:\n%s" message for `<Clipboard>` with the engine's reason text and
leaves the shown image; the message code of `OpenFile` is factored into one helper
(`ShowOpenError`) used by both. `OpenFile` already handles the rest that the old `CMD_PASTE` code
did by hand and missed (comment freed, feature 111's `ForgetRelease`, sequence timer, title, zoom in
full screen, status bar, no history entry for an attached bitmap).

The engine's `WicLoadFromClipboard` stays a graceful stub (no caller left); its comment says why.

Maintainer decisions followed: none (the item has no `## Decisions`).

## Technical Context

**Language/Version**: C++20 (MSVC v143, `/std:c++latest`), WinAPI
**Primary Dependencies**: PictView plug-in (`src/plugins/pictview`), its WIC engine (`wicengine.cpp`)
**Storage**: N/A (nothing stored; the clipboard is only read)
**Testing**: build (`build.cmd`), encoding guard; GUI rows with a picture on the clipboard are NOT DRIVEN (the maintainer's clipboard; see research R3) - release-checklist lines; independent review
**Target Platform**: Windows 11 x64
**Project Type**: desktop application plug-in
**Performance Goals**: the clipboard read waits at most ~100 ms when another program holds the clipboard
**Constraints**: never change or take ownership of the clipboard's data; no new UI strings
**Scale/Scope**: one plug-in, two source files (`render1.cpp`, `renderer.h`) + a comment in `wicengine.cpp`

## Constitution Check

- **I Build reproducibility**: no new dependency, no build change. PASS
- **II Backward compatibility**: plug-in ABI untouched (the PV engine table is internal to `pictview.spl`); the command, its key and its enable rule are unchanged. PASS
- **III Incremental modernization**: restores a command lost in 006 using the existing attach path. PASS
- **IV Windows commitment**: plain Win32 clipboard API. PASS
- **V Plugin architecture preservation**: change inside one plug-in. PASS
- **VI UI consistency**: existing texts and message box reused; no new strings, so no translation refresh. PASS
- Standing rules: no path or name handled (the title is a resource text, converted as feature 130 does); no user file touched; `PRIVACY.md` unaffected (local clipboard read, no network, nothing stored). PASS

Post-design re-check: unchanged, PASS.

## Project Structure

### Documentation (this feature)

```text
specs/440-clipboard-bitmap-pictview/
├── spec.md
├── plan.md
├── research.md
├── data-model.md
├── quickstart.md
├── fix-log.md
└── tasks.md
```

No `contracts/`: no interface other components rely on changes (the PV engine table keeps its stub
slot, the plug-in ABI is untouched).

### Source Code (repository root)

```text
src/plugins/pictview/
├── render1.cpp     # CMD_PASTE -> PasteFromClipboard(); OpenFile's error message -> ShowOpenError()
├── renderer.h      # the two new CRendererWindow methods
└── wicengine.cpp   # comment on the WicLoadFromClipboard stub (no caller)
```

**Structure Decision**: the change stays in the PictView renderer, beside the capture / scan paths
it reuses. No pure decision worth a `src/common` header (stop-rules §2.5): the logic is "read the
clipboard bitmap, else report"; the retry count is a constant.

## Complexity Tracking

None.
