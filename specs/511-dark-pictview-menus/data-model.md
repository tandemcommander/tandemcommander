# Data model - 511-dark-pictview-menus

No stored data changes. Two pure values:

## Disabled-item look (`src/common/themes_menu.h`)

| Input | Output |
|---|---|
| `dark` (the program's Dark theme active; High Contrast turns it off) | `ThemeMenuDisabledIsFlat(dark)`: true in Dark - one flat pass; false - the caller's classic etched code, unchanged |
| `selected` (the item is the highlighted row) | `ThemeMenuDisabledInkIndex(selected)`: `COLOR_INACTIVECAPTIONTEXT` when selected, else `COLOR_GRAYTEXT` - an index into the theme's system colours (`ThemeSysColor`, `ThemeSysColorBrush`) |

Validation (saltests on `THEME_DARK_SYSCOLORS`): ink vs `COLOR_MENU` / `COLOR_BTNFACE` >= 3.0 and
<= 0.75 x (`COLOR_BTNTEXT` vs face); selected ink vs `COLOR_HIGHLIGHT` >= 3.0; both neutral; the
flat look only in Dark.

## PictView default background

`vceBackground` with `SCF_DEFAULT`: Dark `RGB(32,32,32)`, Default `GetSysColor(COLOR_APPWORKSPACE)`;
recomputed by `RebuildColors` at start, on a colours / theme change and in the Colors page. A value
without `SCF_DEFAULT` is the user's and is never changed.
