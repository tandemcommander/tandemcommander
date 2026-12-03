# Contract change: browser-like *Go to Shortcut* moves to Ctrl+Shift+L (feature 449)

**Decided by**: the maintainer, clarify Q009 (2026-12-03). Amends feature 312's
`contracts/tab-keys.md`.

| Mode | Before 449 | From 449 |
|---|---|---|
| Classic tab shortcuts (default) | Ctrl+T = Go to Shortcut; Ctrl+Shift+G no action | unchanged; Ctrl+Shift+G = Git Client *Open Repository* (plug-in default) |
| Browser-like tab shortcuts (opt-in) | Ctrl+Shift+G = Go to Shortcut | **Ctrl+Shift+L** = Go to Shortcut; Ctrl+Shift+G = Git Client |

- `src/common/saltabs.cpp` key table: the row `{'G', CTRL|SHIFT, stkaNone, stkaGoToShortcut}`
  becomes `{'L', CTRL|SHIFT, stkaNone, stkaGoToShortcut}`.
- `IsSalHotKey` (`src/keyboard.cpp`): Ctrl+Shift+L is reserved for the program (so no plug-in
  can be bound to it); Ctrl+Shift+G is no longer reserved (a plug-in may hold it).
  `IsSalHotKeyKeptAtLoad` keeps its existing entries.
- Every shipped plug-in is checked: none uses Ctrl+Shift+L (grep `SALHOTKEY('L'`).
- `help/src/hh/salamand/shortcuts_keyboard.htm` and the 312 help text name Ctrl+Shift+L for the
  browser-like mode and Ctrl+Shift+G for the Git Client.
- `saltests`: the 312 key-table tests expect 'L'.
- `CHANGELOG.md` (unreleased): users of the browser-like mode are told the key moved.
