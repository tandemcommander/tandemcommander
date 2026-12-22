# Quickstart: 530

1. `.\build.cmd` - BUILD SUCCEEDED; `build\tandemcommander\Debug_x64\saltests\saltests.exe` - 0 failed.
2. `powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\530-viewer-utf16-text\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\530-viewer-utf16-text\probe\utf530_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"` - every row PASS.
3. The same with `speed530.ps1` on the Release build; compare with `probe\speed_before.txt`.
4. Regression: probes of 446, 398, 397, 311.
5. By hand: `'žlutý привет 中文' > t.txt` in PowerShell 5.1, Alt+F3 on it.
