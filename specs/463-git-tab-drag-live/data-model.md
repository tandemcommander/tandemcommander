# Data model - 463

All state is in memory, per strip window; nothing is stored.

## CGcTabItem (frame -> strip, rebuilt on every change)

| Field | New | Meaning |
|---|---|---|
| `Id` | yes | the frame's `CGcTabRepo::Id` of a repository tab; `-1` for the *New Tab* page. Stable across rebuilds and reorders |
| `Rect`, `CloseRect` | - | the layout place (462: with a drag on, the order shown has the dragged item at its slot) |

## CGcTabs drag state (462, extended)

| Field | Meaning |
|---|---|
| `Pressed`, `DragOn`, `PressItem`, `DragFrom`, `DragSlot`, `DragCount`, `DragTitle`, `SwallowUp` | 462, unchanged |
| `GrabDx` (new) | pointer x - the pressed item's left at the press |
| `DragLeft` (new) | the dragged item's drawn left (clamped, FR-001) |

## Glide (new)

`std::vector<CGcTabGlide>`: `{ int Id; int From; int Cur; DWORD Start; }` - an item drawn at
`Rect.left + Cur`, `Cur` easing from `From` to 0 over `GC_TAB_GLIDE_MS` (150). An entry is removed
when `Cur` reaches 0. `GlideArmed` (bool): the next `Relayout` starts glides from the drawn
positions taken before it (set by the drop / cancel).

State transitions:

- idle -> pressed (button down on a repository tab; a glide in progress ends at once)
- pressed -> dragging (moved > drag distance, >= 2 repository tabs): timer on, tooltips off
- dragging: pointer move -> `DragLeft`; slot change -> relayout with glides of the others
- dragging -> gliding (release: drop; Esc / cancel mode / capture lost: cancel) -> idle when
  every glide reached 0 (timer off)
- any state -> idle at once: the items' id set changed, a press, the window destroyed
