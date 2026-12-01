# Research - 440 clipboard bitmap in PictView

## R1 Why Ctrl+Shift+B does nothing

- Decision: the cause is PictView's engine, not Windows 11 and not the key.
- Evidence (HEAD c75c1737): the core does not bind Ctrl+Shift+B (`src/keyboard.cpp` case `'B'`
  lists only none / Ctrl / Alt / Shift); `CPlugins::HandleKeyDown` (`plugins2.cpp`) finds PictView's
  hot key (`pictview.cpp` `AddMenuItem(IDS_VIEW_BMP_IN_CLIPBOARD, SALHOTKEY('B', Ctrl|Shift),
  CMD_PASTE)`, enabled while `IsClipboardFormatAvailable(CF_BITMAP)`); `ExecuteMenuItem` opens a
  viewer thread with the name `<<Clipboard>>`, which shows the window and posts `CMD_PASTE`;
  `render1.cpp` `CMD_PASTE` calls `PVW32DLL.PVLoadFromClipboard` = `WicLoadFromClipboard`
  (`wicengine.cpp`), a stub since feature 006 (`specs/006-fix-pictview-plugin/validation-results.md`:
  "graceful stubs") returning `PVC_UNSUP_FILE_TYPE`; a failure is ignored.

## R2 How to load the picture

- Decision: read `CF_BITMAP`, copy it, and open the copy through `OpenFile(name, -1, hBmp)` - the
  path of Screen Capture (`render2.cpp`) and Scan (`pictview.cpp` `OpenScannedImage`).
- Rationale: one maintained open path (feature 111 release state, comments, title, zoom, status bar,
  no history entry); `AttachBitmap` already turns any `HBITMAP` into the engine's 32-bit DIB with
  `GetDIBits`. Windows synthesizes `CF_BITMAP` from `CF_DIB` / `CF_DIBV5`, which is what the
  Snipping Tool, Print Screen and browsers place; the menu's enable rule already asks for
  `CF_BITMAP`, so what is offered and what is read are the same format.
- Alternatives: (a) implement `WicLoadFromClipboard` in the engine and keep the old `CMD_PASTE`
  body - rejected: that body sets the view state by hand and misses feature 111's `ForgetRelease`,
  the comment and the title; (b) decode `CF_DIBV5` / `PNG` to keep alpha - rejected (conservative:
  the command is "View Bitmap", captures and scans are opaque, Open Salamander pasted opaque);
  (c) change `OpenFile` not to delete the bitmap - rejected: three callers rely on the ownership
  transfer; a `CopyImage` costs one transient copy.

## R3 Can a probe drive it?

- Decision: no - the rows with a picture on the clipboard are owed to a person.
- Measured 2026-12-01: the hidden desktop is in `WinSta0` and shares the maintainer's clipboard
  (writing it would destroy their data). A private window station: `CreateWindowStation` with a
  name -> error 5; with no name it opens the logon session's `Service-0x0-…$` station, where a
  child process ran (confirmed by its station name) but `OpenClipboard` -> error 5 (and the .NET
  clipboard failed). The maintainer's clipboard sequence number was unchanged (144 -> 144).
  Precedents: features 12N ("every clipboard row is a person's step"), 120, 375.

## R4 Clipboard held by another program

- Decision: up to 5 attempts of `OpenClipboard`, 20 ms apart (~100 ms), then the error message.
- Rationale: a user command may wait briefly (feature 375 measured the core's 10 x 10 ms retry as a
  problem only for an idle check on every activation, not for a command).
