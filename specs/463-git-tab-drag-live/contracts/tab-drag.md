# Contract - the Git Client tab strip's live drag (463)

Extends `specs/462-git-tab-order-drag/contracts/tab-strip.md`. Internal to the plug-in (no plug-in
interface change).

## Pure rules (`src/common/salgitpage.h`, header-only)

- `int SalGitDragSlotAt(const int* widths, int count, int from, int maxSlot, int left)` -
  `widths` in the strip's own order (the dragged item at `from`); `L(j)` = the sum of the first j
  widths of the order without the dragged item. Moving right (`left >= L(from)`): the largest
  `j <= maxSlot` with `L(j) <= left`; moving left: the smallest `j` with `left <= L(j)`. Result in
  `[0, maxSlot]`; `from` and `maxSlot` clamped into the items; no widths -> 0. Replaces
  `SalGitDragSlot` (462).
- `int SalGitDragLeftMax(const int* widths, int count, int from, int maxSlot)` = `L(maxSlot)`:
  the largest drawn left of the dragged item (its right edge at the end of the run of slots
  `0..maxSlot`).
- `int SalGitEaseOut(int elapsedMs, int durationMs)` - `1 - (1 - t)^3` in 0..1000; equal to
  `SalTabEaseOut` (core) for every input.
- `int SalGitGlideOffset(int from, int elapsedMs, int durationMs)` - `from - from * ease / 1000`
  (0 at or after the duration; `from` at 0 ms).

## Widget (`CGcTabs`)

- Drag start (462 conditions): timer `GC_TABS_TIMER` every 16 ms (Esc read by
  `GetAsyncKeyState`), tooltips deactivated.
- Pointer move: `DragLeft = clamp(x - GrabDx, 0, SalGitDragLeftMax)`; `DragSlot =
  SalGitDragSlotAt(...)`; a changed slot relays out with glides.
- Release: glides armed, the strip's order restored, then `WM_GC_TABMOVE` sent (462) or
  `GCN_TAB_SELECT` (the same place); the frame's rebuild glides every tab from where it was drawn.
- Cancel (`CancelDrag`, timer Esc, `WM_CANCELMODE`, `WM_CAPTURECHANGED`): glides armed, order
  restored; the release is swallowed (462).
- A press ends every glide. A change of the items' id set ends a drag (462) and every glide.
- Animation effects off (`SPI_GETCLIENTAREAANIMATION` FALSE, or Debug `TC463_GIT_NOANIM` set):
  no glide is started.
- Paint: items at `Rect + offset`; the dragged item last at `DragLeft`, opaque (strip fill, then
  its active / hover back); separators hidden while a drag or a glide is on.
- Seams: `GC_TABS_ITEMRECT` (`WM_USER + 1`, 462) = the layout rect; `GC_TABS_DRAWNRECT`
  (`WM_USER + 2`) = `MAKELRESULT(drawn left, drawn right)`, `-1` outside.
