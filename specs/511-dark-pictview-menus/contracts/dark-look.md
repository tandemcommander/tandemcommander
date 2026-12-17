# Contract - the Dark look of feature 511

No plug-in interface change (`LAST_VERSION_OF_SALAMANDER` unchanged). What the program promises:

## Core shared popup menu (`CGUIMenuPopupAbstract`, every user)

| State | Dark | Default |
|---|---|---|
| disabled item text | flat `COLOR_GRAYTEXT` of the Dark palette (`#969696`) | unchanged: etched 3DHILIGHT + 3DSHADOW |
| disabled item text, selected row | flat `#AAAAAA` (`COLOR_INACTIVECAPTIONTEXT`) on the selection | unchanged: `COLOR_BTNFACE` |
| disabled icon / check mark / monochrome bitmap item | flat silhouette in `#969696`, no offset copy - also on a selected row, where the icon cell keeps the menu background (it is not part of the selection) | unchanged |
| disabled submenu arrow | flat, in the text's colour of its row (`#969696`, selected `#AAAAAA`) | unchanged |
| disabled 32-bit item bitmap (alpha) | unchanged: drawn at half opacity, as before | unchanged |
| separators, frame, enabled items | unchanged | unchanged |

An owner-drawn item (`MENU_TYPE_OWNERDRAW`, shell extensions) draws itself as before.

## Disabled radio buttons in dialogs (core theme, every dialog the theme reaches)

Dark draws radio buttons classically (049). A disabled one's label was etched with the real system
colours (`#FFFFFF` + `#A0A0A0`, brighter than enabled labels); it is now flat `#969696`, the same as a
disabled menu item (`ThemeDisabledEtchRemap`, `src/common/themes_menu.h`). Default: unchanged.

## Plug-in property sheets (winliblt `CPropertyDialog` + `ThemeSubclassPropSheetFrame`)

In Dark the frame, the button row and the tab strip are dark (tab strip painted by the core:
selected tab merges with the page, other tabs darker, text `COLOR_BTNTEXT` / `COLOR_INACTIVECAPTIONTEXT`,
focus rectangle with keyboard cues). Default: the system's drawing, untouched. A plug-in that centres
its sheet uses `spl_sheetcenter.h` (a comctl subclass that removes itself), never a
`SetWindowLongPtr` subclass that is restored later - that drops the core's Dark subclass.

## PictView

| Element | Dark | Default |
|---|---|---|
| rebar background / band borders / line under the menu bar | `COLOR_BTNFACE` / BTNHIGHLIGHT + BTNSHADOW | system colours (unchanged) |
| image window client edge | outer 3DSHADOW `#1A1A1A` / 3DHILIGHT `#464646`, inner 3DDKSHADOW `#101010` / 3DLIGHT `#3A3A3A` | system |
| default background around the picture | `#202020` | `COLOR_APPWORKSPACE` |
| user-set background | kept | kept |
| Histogram window | dark title bar, separator lines and graph edge in Dark 3D colours | unchanged |

All of it follows a live theme switch.
