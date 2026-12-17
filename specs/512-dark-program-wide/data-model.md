# Data model - 512-dark-program-wide

No stored data changes. The entities are the run's artefacts (formats in `contracts/`) and the
pure rules of the new header.

## Material set

- label (`before`, `after1`, ...), build commit, probe results
- capture: id, theme (`DARK` / `DEFAULT`), file, window, what, state, notes (`index.tsv`)

## Finding

- id (`A-nn` / `B-nn` / `C-nn` from a reviewer; `F-nn` consolidated)
- where, captures, measured colours, why wrong, severity, proposal
- status: `fix` -> `done` (a checker accepted it) | `limit` | `inbox` | `next item`
- package: I1 / I2 / I3; history per iteration (`DONE` / `RETURN` and the reason)

## Palette table

- control kind x state -> fill, border, mark / text (each a `COLOR_*` entry of the Dark palette
  `THEME_DARK_SYSCOLORS`, or an explicit colour with the reason), contrast to the face

## Pure rules (`src/common/themes_controls.h`)

- checkbox glyph colours for (checked / unchecked / indeterminate, enabled, dark) -> frame, fill, mark
  palette indexes;
- field border colour for (focused, enabled, dark) -> palette index;
- submenu arrow rectangle for (item rectangle, DPI) -> the triangle's box;
- in Default every rule returns "native" (no repaint).

State transitions of a control's look: rest <-> focused (focus messages), enabled <-> disabled
(`WM_ENABLE`), checked states (`BM_SETCHECK`, click), theme Dark <-> Default (live switch: the
subclass becomes inert in Default).
