# Quickstart - 469

1. `.\build.cmd` -> BUILD SUCCEEDED.
2. `& "build\tandemcommander\Debug_x64\saltests\saltests.exe"` -> `saltests: <n> checks, 0 failed`
   (the 469 checks of `salelbtext.h` among them).
3. Probe (PowerShell, repository root):
   `powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\469-find-ignore-long-path\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\469-find-ignore-long-path\probe\find469_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label after"`
   -> every row PASS (rows log, load, edit-empty, edit-char, edit-replace, edit-new, search,
   options-rename), registry restored identical,
   fixture removed.
