# Research - 463 Git Client live tab drag

## R1 - How the panel strip does it (the model)

`src/tabwnd.cpp` (features 404, 405, 413):

- `StartDrag` after `SM_CXDRAG` / `SM_CYDRAG`: an `Anim` array (one offset per tab), `DragX` =
  the dragged tab's drawn left, the tooltip hidden, the 16 ms timer started (it also reads Esc).
- `UpdateDrag(x)`: `left = x - GrabOffset` clamped to the visible run; `SalTabDragSlot` gives the
  slot; when it changes every other tab gets a target offset `(SalTabDragPosition - i) * width`
  from its current offset (`SetAnimTarget`: `From = Cur`, `Start = now`; animation effects off ->
  `Cur = To` at once).
- `EndDrag(apply)`: the drawn lefts of every tab are taken, the order is changed once
  (`MoveTab`), the strip laid out, and each tab's offset set to `drawn - new left` easing to 0.
- `WM_TIMER`: Esc by `GetAsyncKeyState` cancels the drag; `AnimStep` advances
  (`SalTabEaseOut(now - Start, 150)`), repaints when an offset changed; the timer stops when
  nothing moves and no drag is on.
- Paint: separators hidden while anything moves; the dragged tab painted last (on top) with the
  hover / active back; a press during a glide stops it (`StopAnim`).

Decision: the same behaviour, values and order of painting. Rationale: the item asks for
"exactly the same". Alternatives: a ghost image under the pointer (the shell's drag image) -
rejected: not what the panel strip does.

## R2 - Offsets keyed by item, not by index

The Git strip's items are rebuilt by the frame (`CGcFrame::UpdateTabs` -> `Tabs.clear()` + push,
then `Relayout`) on every change; a drop is a `SendMessage(WM_GC_TABMOVE)` whose handler moves the
tab, activates it (`ActivateTab` -> `UpdateTabs`) and returns. Index-keyed offsets (the panel's
`Anim[i]`) would be stale after the rebuild.

Decision: every item carries a stable `Id` (the frame's `CGcTabRepo::Id`; the page `-1`); the
strip keeps `Glide` entries keyed by `Id`; `Relayout` - while a drag is on, a glide runs or a glide
was armed by the drop / cancel - takes every item's drawn left by `Id` before it lays out and,
after, gives each item whose layout left changed an offset `drawn - new left` easing to 0
("first, last, invert, play"). Any other relayout (a resize, a tab opened or closed while nothing
moves) places the tabs at once, as now. Rationale: one mechanism covers the slide (slot changed),
the drop glide (reordered by the frame) and the cancel glide (order restored). A change of the
items' `Id` set while a drag or a glide is on ends both (462 FR-014; spec FR-009).

Alternatives: compute the drop mapping by indices as the panel does - rejected: the frame
re-sorts and may add the page; ids are exact.

## R3 - The landing rule for unequal widths

The panel's `SalTabDragSlot(count, width, left, from)`: moving right (left >= from * w) slot =
floor(left / w); moving left: the smallest j with left <= j * w. Positions `j * w` are the lefts the
dragged tab would have at slot j. 462's `SalGitDragSlot` (the pointer past the neighbour's
middle) needs about a whole neighbour plus half more than the panel and depends on the current
slot.

Decision: `SalGitDragSlotAt(widths, count, from, maxSlot, left)`: `L(j)` = the sum of the widths of
the first j other items (the order without the dragged one) = the left the dragged tab has at slot
j. Moving right (left >= L(from)): the largest j <= maxSlot with `L(j) <= left`; moving left: the
smallest j with `left <= L(j)`. Equal widths -> identical to `SalTabDragSlot` (saltests compare
every left of sweeps); left clamped to [0, L(maxSlot)] -> slot 0 and maxSlot reachable; a pure
function of `left` (no state) -> no flipping at a still pointer. 462's function is removed with
its test (its only caller is replaced).

## R4 - The ease and "animation effects off"

The plug-in cannot link `src/common/saltabs.cpp`. Decision: `SalGitEaseOut(elapsed, duration)` in
`salgitpage.h`, the same formula and rounding; saltests check it equals `SalTabEaseOut` for
0..200 ms. Animation effects: `SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION)` read when a
glide would start; the Debug build's `TC463_GIT_NOANIM` (environment) forces "off" for the probe -
the probe never touches the user's Windows setting.

## R5 - Esc

The frame's `CM_ESCAPE` already calls `TabStrip.CancelDrag()` (462). Decision: keep it and also
read Esc in the drag's timer (`GetAsyncKeyState(VK_ESCAPE)`), as the panel strip does; both end
in the same cancel (the second finds nothing to do).

## R6 - Probe observation

Decision: `GC_TABS_DRAWNRECT` (`WM_USER + 2`): `MAKELRESULT(drawn left, drawn right)`; plus the
painted strip itself (`PrintWindow` -> horizontal ink comparison) so the "follows the pointer"
claim is checked on pixels too (CLAUDE.md: a probe checks the painted pixels, not only state).
Drawn lefts are never negative (the dragged left is clamped to >= 0, a glide interpolates between
non-negative positions), so the 16-bit packing is safe.
