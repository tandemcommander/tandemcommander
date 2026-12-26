# Data model

Nothing is stored. Marks on windows (properties, gone with the window):

| Mark | Set by | Meaning |
|---|---|---|
| `SalThemeDark` (exists) | `ThemeApplyToTopLevel`, `ThemeApplyToDialog` in Dark | darkened by the engine; the way back restores the children |
| `SalThemeTitle` | `ThemeApplyToTopLevel` called for a window, both themes | its title bar follows a switch, set by the core |
| `SalThemeDialog` | `ThemeApplyToDialog` for a window that is not a child, both themes | it gets the registered message `TandemCommanderThemeSwitched` and re-themes itself |

A switch: palette -> graphics -> events to panels and plug-ins (as before) -> main window (as before) -> marked windows of the process.
