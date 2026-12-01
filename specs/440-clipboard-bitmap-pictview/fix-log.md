# Fix log - 440-clipboard-bitmap-pictview

Backlog item `ctrl-shift-b-to-pictview` (GitHub issue #37): "Ctrl+Shift+B used to paste the
clipboard content (a screenshot) into PictView in Salamander; it does not work in Tandem - a
Windows 11 limitation?" The item has no `## Decisions`; *Expected* was not written - read from the
*Problem*: the command shows the clipboard's picture in PictView again.

## Measurement before (HEAD c75c1737, `main`)

By reading the whole chain (a GUI reproduction needs a picture on the clipboard - see below):

1. Key: the core does not bind Ctrl+Shift+B (`src/keyboard.cpp` `case 'B'`: none / Ctrl / Alt /
   Shift only); the panel's `CPlugins::HandleKeyDown` (`plugins2.cpp`, called from
   `fileswn0.cpp`) finds PictView's hot key.
2. PictView registers it: `pictview.cpp` `AddMenuItem(IDS_VIEW_BMP_IN_CLIPBOARD,
   SALHOTKEY('B', HOTKEYF_CONTROL | HOTKEYF_SHIFT), CMD_PASTE, …)`, enabled while
   `IsClipboardFormatAvailable(CF_BITMAP)` (`GetMenuItemState`). Windows reports a synthesized
   `CF_BITMAP` for a `CF_DIB` / `CF_DIBV5` (what Win+Shift+S puts there), so with a screenshot
   the command is enabled.
3. `ExecuteMenuItem` -> name `<<Clipboard>>` -> viewer thread: shows the window and posts
   `WM_COMMAND CMD_PASTE`.
4. `render1.cpp` `case CMD_PASTE:` calls `PVW32DLL.PVLoadFromClipboard`, which since feature 006
   is `WicLoadFromClipboard` (`wicengine.cpp`, "Graceful stubs"), returning `PVC_UNSUP_FILE_TYPE`
   always (006 `validation-results.md` lists it among the stubs). `CMD_PASTE` does nothing on a
   failure.

Result: Ctrl+Shift+B opens an empty PictView window without any message; the viewer's own
Edit > Paste does nothing. Not a Windows 11 limitation - lost with the WIC engine in 006.

The old `CMD_PASTE` body, beyond the stub, also set the view state by hand and missed what
`OpenFile` does since: feature 111's `ForgetRelease` (a pasted image would leave the "shown image
let its file go" state of the previous file), `FreeComment`, `SetTitle`, `UpdateInfos`.

### Can a probe reproduce it? (research R3)

No - it would have to put a picture on the clipboard, which is the maintainer's (the hidden desktop
is a desktop of `WinSta0` and shares its clipboard). Tried a private window station (2026-12-01,
scripts in `%TEMP%\tcclip_exp`):

- `CreateWindowStationW("tc_ws_exp_<pid>", …)` -> NULL, error 5 (access denied) with both
  `GENERIC_ALL` and `WINSTA_ALL_ACCESS`;
- `CreateWindowStationW(NULL, …)` -> the logon session's `Service-0x0-5408f3d8$`; a child process
  started there (`lpDesktop = 'Service-0x0-5408f3d8$\Default'`, it printed that station's name)
  could create a window and a bitmap, but `OpenClipboard` -> FALSE, error 5; the .NET
  `Clipboard.SetImage` failed too;
- the maintainer's clipboard sequence number before / after: 144 / 144 (untouched).

So the clipboard rows are NOT DRIVEN and owed to a person (stop-rules rule 9), as in features
12N, 120 and 375.

## Decisions (autonomous run)

See spec *Clarifications*: `CF_BITMAP` only (the command's existing enable rule); a failure shows
the existing "Could not open file <Clipboard>" message and keeps the shown image; opaque, as
captures and scans.

## Implementation
- `src/plugins/pictview/render1.cpp`: new `CRendererWindow::PasteFromClipboard()` -
  `OpenClipboard(HWindow)` (5 attempts, 20 ms apart), `GetClipboardData(CF_BITMAP)`,
  `CopyImage` (the clipboard keeps its own bitmap; `OpenFile` deletes the one it gets),
  `CloseClipboard`, then `OpenFile(LoadStr(IDS_CLIPBOARD_TITLE), -1, copy)` - the path of Screen
  Capture (`render2.cpp`) and Scan (`OpenScannedImage`); `EnumFilesSourceUID = -1` only on success
  (a failure keeps the old image and its walk through the panel); enablers and toolbar updated.
  A failure before `OpenFile` shows the viewer's existing message (`IDS_ERROR_OPENING`, "Could not
  open file <Clipboard>:") with the engine's reason - clipboard busy / denied:
  `PVC_CANNOT_OPEN_FILE`; no bitmap any more: `PVC_UNSUP_FILE_TYPE`; copy failed: `PVC_OOM`.
  `case CMD_PASTE:` now calls it (the hand-made view state of the old body is gone - `OpenFile`
  does it, plus feature 111's `ForgetRelease`, `FreeComment`, `SetTitle`, `UpdateInfos`).
- `OpenFile`'s message code moved unchanged into `CRendererWindow::ShowOpenError(name, code)`.
- `src/plugins/pictview/renderer.h`: the two declarations.
- `src/plugins/pictview/wicengine.cpp`: the stub `WicLoadFromClipboard` stays (no caller); its
  comment says so.
- No UI string, menu or dialog changed (no `.slt` refresh); the enable rules
  (`GetMenuItemState` CF_BITMAP, `vwePaste`) are unchanged (FR-006).
- T005 (by reading): the viewer's Edit > Paste posts `CMD_PASTE` 105 to the same handler (the
  viewer window forwards `WM_COMMAND` to the renderer, `pictview.cpp`; `CMD_PASTE` is not gated by
  an enabler in `OnCommand`); `OpenFile(name, -1, hBmp)` calls `ForgetRelease` on success, keeps
  `eZoomFullScreen` when the window is in full screen (`showCmd == -1` branch) and on a failure
  closes the new handle and restores the old one (`PVHandle = OldPVHandle`).

## Checks

- `.\build.cmd` -> `BUILD SUCCEEDED` (Debug x64); `pictview.spl` rebuilt (timestamps checked).
- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- clang-format (VS 2022 LLVM) on the three files: the new lines are formatted; the only
  differences are three pre-existing ones in `render1.cpp` (includes, `CreateFileW` lines).
- saltests: not run - no change in the core or `src/common/`.

## Probe `probe/pv440_probe.ps1` (hidden desktop)

Read-only towards the clipboard (format and size only; the sequence number is checked before and
after). Measured on the hidden desktop: `IsClipboardFormatAvailable` answers, `OpenClipboard`
fails with error 5 - so the Paste row there is the "clipboard cannot be opened" branch (the same
as a locked workstation or a program holding the clipboard); the branch with a real picture is the
person's (release checklist).

| Row | pre-440 `pictview.spl` (built from `main`'s sources) | 440 |
|---|---|---|
| paste-none OPEN (pic.png 40 x 30) | PASS | PASS |
| paste-none PASTE | **FAIL**: no message, nothing (silent) | PASS: "Could not open file <Clipboard>: The file cannot be opened.", pic.png 40 x 30 kept, clipboard sequence 144 -> 144 |
| bad-file MSG | PASS "Could not open file ...\bad.png: The image file is damaged ..." | PASS, identical text (ShowOpenError refactor) |
| END rows | PASS | PASS |
| key (Ctrl+Shift+B) | NOT DRIVEN (no real keyboard) | NOT DRIVEN |

Totals: before PASS 4 / FAIL 1 / NOT DRIVEN 1 (`probe/result_before.txt`); after PASS 5 / FAIL 0 /
NOT DRIVEN 1 (`probe/result_after.txt`). Registry restored and identical in every run. The
negative control was made by checking out `main`'s three PictView sources, building (only
`pictview.spl` relinked), running the probe and checking the feature's sources out again and
rebuilding (`pictview.spl` 13:18:53).

## Regression probes (hidden desktop, the 440 build)

- `specs/267-pictview-exif-rotate/probe/pv267_probe.ps1` -> PASS 59, FAIL 0, NOT DRIVEN 7 (the
  `real-*` rows need `-RealRoot`) - `probe/regress_pv267.txt`.
- `specs/120-pictview-leftovers/probe/pv120_probe.ps1` -> PASS 20, FAIL 0, NOT DRIVEN 2 (the
  pipette rows need the real mouse) - `probe/regress_pv120.txt`.

## Owed to a person

Two lines added to `manual-checks-owed-before-the-next-release` *Steps*: Ctrl+Shift+B with a real
screenshot (picture shown at its size, `<Clipboard>`, Save As, the clipboard still pastes
elsewhere); Edit > Paste in an open viewer (and grayed with only text on the clipboard).
