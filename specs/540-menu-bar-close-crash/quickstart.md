# Quickstart - 540
1. `.\build.cmd` -> `BUILD SUCCEEDED`; `saltests.exe` -> `0 failed`.
2. `powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\540-menu-bar-close-crash\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\540-menu-bar-close-crash\probe\menuclose_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"` -> every row PASS (`-Only DB-*` runs a part).
3. By hand: F3 on a `.csv`, open a menu, close the window from the taskbar -> the window closes, the program goes on.
