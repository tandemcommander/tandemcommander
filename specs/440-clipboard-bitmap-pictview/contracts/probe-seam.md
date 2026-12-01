# Contract: the probe seam of feature 440 (Debug builds only)

PictView's paste (`CRendererWindow::PasteFromClipboard`, `src/plugins/pictview/render1.cpp`) has a
seam so that a probe on the hidden desktop can drive the successful paste: that desktop cannot
open the clipboard (`OpenClipboard` fails with error 5) and a probe must never write the
maintainer's clipboard. It exists **only in Debug builds** (`#ifdef _DEBUG`, the convention of
feature 125's `TC_PROBE_UNC_*`); a Release `pictview.spl` must not contain the name below
(checked by a string search, `fix-log.md` *Review 5*).

| Environment variable | Effect on `PasteFromClipboard` |
|---|---|
| `TC_PROBE_PASTE_BITMAP` | when set to `<width>x<height>` (1..20000 each): the clipboard is not opened; the paste opens a device bitmap of that size filled with one color, through the same `OpenFile(<Clipboard>, -1, hBmp)` path. Set to anything else: the paste fails with `PVC_OOM` ("Not enough memory to process the image.") - the failure path. Not set: the clipboard as in the product. |

The variable is read at every paste by the viewer's thread. It changes nothing else: the menu
enablers still look at the real clipboard (`IsClipboardFormatAvailable(CF_BITMAP)`), so a probe
posts `CMD_PASTE` (105) to the viewer window instead of using a menu.
