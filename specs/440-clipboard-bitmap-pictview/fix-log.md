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
