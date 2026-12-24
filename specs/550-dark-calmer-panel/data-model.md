# Rules and values - 550

The values are those of the backlog item (section *Approach*), kept in `src/common/themes_palette.h`, one per line.

## Corner of a push button

| Pixel | Action |
|---|---|
| band of 2 along the edges | as before (feature 512) |
| (2,2), (3,2), (2,3), (4,2), (2,4) from each corner | neutral and brighter than the target: target; else kept |
| all others | never visited |

## Colour of a column (Dark; outside Dark always "as before")

| `FullRowSelect` | Row | Mask | Ext | Other columns |
|---|---|---|---|---|
| on | cursor, selected or hot | any | name | name |
| on | ordinary | own `NormalFg` | name | name |
| on | ordinary | none / default | name | 142 (158 while tinted) |
| off | cursor with `FullRowHighlight` | none / both default | `ITEM_FG_NORMAL` | `ITEM_FG_HIGHLIGHT` |
| off | cursor with `FullRowHighlight` | own `HighlightFg` or `NormalFg` | the mask's `HighlightFg` | the mask's `HighlightFg` |
| off | any other | own `NormalFg` | the mask's | the mask's |
| off | any other | none / default | `ITEM_FG_NORMAL` | 142 (158 while tinted) |

`DRAWFLAG_MASK` and `DRAWFLAG_DRAGDROP`: as before. A mask with the default `NormalFg` and its own `HighlightFg` colours the cursor's row only.

## One pixel of an icon

gray = `GetGrayscaleFromRGB`; channel = gray + (channel - gray) * 205 / 256 limited to 0..255; alpha = (alpha * 210 + 128) / 256. Then the blending of `DrawALPHA` /
`AlphaBlend` unchanged; the tint is applied where the original alpha is above 127.
