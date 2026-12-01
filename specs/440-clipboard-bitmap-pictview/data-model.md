# Data model - 440

No stored data. The only state involved is the viewer's shown image:

- **Clipboard picture** (read only): the clipboard's `CF_BITMAP` (synthesized by Windows from a
  device-independent bitmap). The viewer copies it; the clipboard's own object is never changed,
  released or replaced.
- **Shown image** (per PictView window): after a successful paste, an attached bitmap named
  `<Clipboard>` (the same state as a capture or a scan: no file behind it, not in the file history,
  Save As proposes the `Clipbrd` name). After a failed paste: unchanged.
