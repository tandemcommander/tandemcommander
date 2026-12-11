# Quickstart: validating 462

## Build and unit checks

```batch
build.cmd
build\Debug_x64\saltests.exe        :: 462 checks in git452_tests.inc, 0 failed
```

## GUI probe (hidden desktop; the probe backs up and restores the product's registry key)

```powershell
powershell -File tools\run_on_hidden_desktop.ps1 -Script specs\462-git-tab-order-drag\probe\probe462.ps1 -Args "-Exe build\Debug_x64\tandemcommander.exe"
```

Rows (see `probe462.ps1`): PAGE-LAST-RESTORE (window for a folder outside a repository with 3
saved tabs: page last and active), ORDER-SLOW (first repository's lookup slowed: order kept),
ACTIVE-RESTORED (saved active tab active, no other activation seen), ACTIVE-FALLBACK, REOPEN-WINDOW,
RESTART (program exit + start), PLUS-LAST, NEWTAB-ROUTE (a menu route with the page open:
inserted before it), DRAG (A over C → B, C, A), DRAG-PAST-PAGE, DRAG-CLICK (below the drag
distance), DRAG-PAGE (the page does not move), DRAG-ESC, DRAG-PERSIST, KEYS (Ctrl+Shift+PgUp/PgDn
commands), BUGREPORTS, LEAKS.

Negative control: the same probe on the build before the change - PAGE-LAST-RESTORE and
ORDER-SLOW fail, the drag / key rows fail (no feature), REOPEN-WINDOW and RESTART pass (the
existing persistence verified).

## Regression

`specs/452-git-client-new-tab-panel/probe/probe452.ps1`, `specs/459-git-window-always-tab/probe/probe459.ps1`,
`specs/460-git-sidebar-expand-state/probe/probe460.ps1`, `inventory.py` (0 failures).

## Person checks (owed)

A real mouse drag in Light / Dark / High Contrast; a drag ended by Alt+Tab; the menu items'
shortcuts shown.
