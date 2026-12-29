# Fix log - 569-configuration-width

Asked for by the maintainer on 2026-12-29: the Configuration window should be resizable in width too; and two icons on the page Confirmations have a black background in Dark.

## Width

- The window locked its width in `WM_GETMINMAXINFO` and turned the side borders off in `WM_NCHITTEST`; the pages could follow the height only (`CElasticLayout`).
- `src/cfgstretch.h`: one table for all pages. Fields, lists, group boxes and lines grow, what stands right of them moves, the two lists of Views share the width. Texts keep their width.
- The places are always computed from the design layout, never from the last one, so nothing drifts. A list gives its spare width to one column.
- Stored as `Configuration Width` (DWORD, pixels of the system scaling, like the height); an older version ignores it.
- On the way: the envelope of the controls below a list started at the screen's 0,0 - wrong for a window on a monitor above the primary one. Found by reading, not reproduced (one monitor in the probe).

## Icons

- In Dark the check box list is 24-bit without a mask (feature 512), so `ImageList_AddIcon` put the icons on black.
- First attempt: the icon drawn on the tree's background in a screen-compatible (32-bit) bitmap. The square became **white**: `DrawIconEx` leaves an alpha channel, the image list then blends the bitmap as a transparent one.
  The probe passed, because it counted black pixels only; the picture showed it. Now a 24-bit bitmap, and the probe compares the corners of both icons with the background.

## Measured (portable Debug build, hidden desktop, `probe/width569_probe.ps1`)

- Dark english / czech / russian, Default english / german, 30 pages each: 12 PASS / 0 FAIL in every run (wider and higher, small again, lists, icons, borders, smallest size, opened again, 144 DPI,
  restart, painting, an editor open in a list of Hot Paths and of Editors).
- What the window painted by itself after four steps wider and four back is the same as a whole repaint: 15 pages in Dark, 9 in Default. The comparison picture (PrintWindow) can catch a long list in the middle of its painting, so
  it is taken again when it differs.
- `tools/test_cfg_stretch.py`: English and 11 translations, 0 errors; four broken tables were all refused.
- saltests: 794,578 checks, 0 failed. `translator.exe` built from scratch.
- NOT DRIVEN: a drag of the border with the real mouse, a second monitor.

## Review

One independent review (refute first, by reading): no MUST. Corrected, the first two reproduced on the build before the correction (`-Edit`):

- An editor open in a list below the list's design bottom got into the batch of `DeferWindowPos` (its parent is the list), and nothing on the page moved. Old for the height; only direct children of the page are taken now.
- An editor open in a `CEditListBox` kept its old width: it follows the list now, with its arrow button.
- Pages without a row of the table reported "No controls to layout!" to the trace: they get no layout object, as before.
- `Configuration Width` is on the list of values the settings import leaves out, like the height.

Left: Confirmations open while the theme is switched keeps the images of the old theme (true for its check boxes since 512). A list view ends a rename itself when its width changes; the typed name is kept (measured).

## Seen, not changed

`tserver.exe` (an internal tool, not shipped) cannot be built: `sheets.cpp` uses functions of features 536 and 546 that its project does not contain. It was so before this change.
