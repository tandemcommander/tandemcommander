# Quickstart: validating the tree view (454)

## Build and unit rules

```batch
python tools\check_encoding.py --strict      :: TOTAL: 0
build.cmd full                               :: BUILD SUCCEEDED (+ language modules)
build\Debug_x64\saltests.exe                 :: "saltests: <n> checks, 0 failed" (TestTreeView454)
```

## GUI probe (hidden desktop, registry backed up and restored)

`powershell -File tools\run_on_hidden_desktop.ps1 -Script specs\454-panel-tree-view\probe\tree454_probe.ps1`

The probe builds a fixture tree under `%TEMP%\tree454`:
- `README.md` at the root and `src\README.md` (twins);
- `src\app\main.cpp`, `docs\`, `empty\`;
- a folder with 6,000 files;
- a junction back to the root (cycle);
- an unreadable folder (deny ACL).

Rows the probe drives and checks:

| Row | Action | Expected |
|---|---|---|
| R1 | Alt+1 on the fixture root | rows `..`, folders, files; template 0 active |
| R2 | Right on `src` | `src` expanded, its children indented by 4 × average char width |
| R3 | F8 on `src\README.md` (confirm) | `src\README.md` gone, root `README.md` intact (SC-003) |
| R4 | F2 rename `src\app\main.cpp` → `main2.cpp` | `src\app\main2.cpp` exists, nothing at the root |
| R5 | F7 with focus on `docs` | new folder created in `docs` |
| R6 | Alt+Shift+Right on root folder with the 6,000-file folder | stops at the limit, notice |
| R7 | expand the junction by Right | not expandable (cycle) |
| R8 | unreadable folder | row marked, no message box |
| R9 | save config, restart, Alt+1 state | root, expansion and focus restored |
| R10 | Clear History | no `Tree State` value in the registry |
| R11 | Dark scheme | chevron and guide pixels differ from the background |
| R12 | Alt+2 | Detailed of the root, as before |

The rows are recorded in `probe/result_*.txt`. Rows that need a real keyboard, mouse or clipboard
are recorded as NOT DRIVEN and owed to a person; see the release checklist item.
