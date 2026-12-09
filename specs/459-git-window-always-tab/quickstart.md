# Quickstart: validating feature 459

Prerequisites: `build.cmd full` (Debug x64), Git on PATH, **no installed `tandemcommander.exe`
running** (the probe shares the registry key and refuses otherwise).

1. Unit rules: `build\tandemcommander\Debug_x64\saltests\saltests.exe` → `0 failed`.
2. GUI probe (hidden desktop, PowerShell, from the repository root):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\459-git-window-always-tab\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\459-git-window-always-tab\probe\probe459.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"
   ```

   Expected: every row PASS except the NOT DRIVEN rows (START-NOPATH, MOUSE-PAINT).
3. Regression: probe 452 (`specs\452-git-client-new-tab-panel\probe\probe452.ps1`, the same way)
   with its rows updated for 459; `python specs\452-git-client-new-tab-panel\probe\inventory.py` → 0 failures.
4. By hand (a person): Ctrl+Shift+G in a folder outside a repository → the page; Esc → the Git
   window is gone. Open a repository, Ctrl+W → the page; hover "+" → grayed, tooltip "A New Tab is
   already open". *Plugins > Git Client > Clone...*, Cancel → the page, not an empty window.
