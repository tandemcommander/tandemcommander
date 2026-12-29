# Fix log - 566-configuration-first-page-flash

Reported by the maintainer on 2026-12-29: in the Dark theme the whole Configuration window flashes when a page is selected for the first time; a page
that was shown before does not flash.

## Cause

A page is created at its first visit. `CCommonPropSheetPage::NotifDlgJustCreated()` then calls `ThemeSubclassPropSheetFrame()` for the frame around it, and that
ran `ThemeApplyToDialog()` for the whole frame each time: `SetWindowTheme` and `InvalidateRect` for the tree, the buttons, the caption and every control of all
pages created before, and an invalidation of the frame itself. The frame has no `WS_CLIPCHILDREN`, so its erased background covered the tree and the buttons
until they were painted again. In the default theme the function does nothing. The property sheets of plug-ins call the same function (`winliblt.cpp`).

## Fix (`src/themes.cpp`)

- `ThemeSubclassPropSheetFrame()` leaves a frame alone that is dark already and has the subclass.
- The frame's subclass themes the frame again at `WM_THEMECHANGED`; before, the next new page did it by chance.

## Measured (portable Debug build, hidden desktop, `probe/flash566_probe.ps1`)

What waits to be painted right after the switch of the page, 29 switches a round:

| | Dark, first visit | Dark, second visit | Default |
|---|---|---|---|
| before | the whole frame (685x458) 28 times, OK 29 times | the page's place only (449x375) | the page's place only |
| after | the page's place only | the page's place only | the page's place only |

Sheets of plug-ins in Dark, OK asked to paint again at first visits: FTP 7 of 7 and File Comparator 2 of 2 before, 0 after. Whole probe: 11 PASS / 3 FAIL before, 14 PASS / 0 FAIL after.

The pictures before and after were compared and looked at: they differ in underlined access keys and in places the hidden desktop had not painted yet, in Default (whose path did not change) too.
A switch of the theme with PictView's sheet open (`552 run552.ps1 -Parts dark3,default3`): all PASS, the pictures of the sheet are the same before and after. No picture is committed.

## Review

One independent review (refute first, by reading the code): no MUST, no SHOULD. Its note left as it is: a change of the system colours while Dark stays on no longer themes the frame
again through its pages; no visible effect is expected, the frame's colours are the program's own and the tree gets its background in `sheets.cpp`. Not measured.
