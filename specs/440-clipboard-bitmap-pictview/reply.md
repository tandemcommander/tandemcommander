state: not-sent

Thanks for the report - it was not a Windows 11 limitation. When PictView's old image library was
replaced by the Windows imaging component (feature 006), *View Bitmap from Clipboard* lost its
implementation: Ctrl+Shift+B opened an empty PictView window and nothing else happened, and the
viewer's own Paste had been removed from its menus.

Fixed in feature 440 (it will be in the next release):

- Ctrl+Shift+B in a panel (Plugins > PictView > View Bitmap from Clipboard) opens the picture on
  the clipboard - a Win+Shift+S / Print Screen screenshot, or an image copied in a browser - in a
  PictView window titled `<Clipboard>`, at its size; Save As saves it.
- Inside an open PictView window, Edit > Paste, the toolbar's Paste button, the context menu's
  Paste and Ctrl+V / Shift+Insert replace the shown image with the clipboard's picture.
- The clipboard is only read: it keeps its picture for other programs.

Limits: the picture is shown opaque (as captures and scans are); a clipboard holding only a
format other than a bitmap (for example a PNG stream alone) is not offered, as in Open
Salamander; when another program holds the clipboard open, the paste says so ("Could not open
file <Clipboard>") and keeps the image shown.
