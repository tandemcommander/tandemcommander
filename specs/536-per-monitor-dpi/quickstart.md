# Quickstart

`build.cmd`, `saltests.exe`, then the probe (needs a hidden desktop, no other instance):

    powershell -File tools\run_on_hidden_desktop.ps1 -Log <log> -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\536-per-monitor-dpi\probe\dpi536_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label after [-Dark]"

Expected: every row PASS. By hand: two monitors with different scaling, see the release checklist.
