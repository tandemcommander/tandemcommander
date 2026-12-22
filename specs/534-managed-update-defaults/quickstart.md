# Quickstart

1. `saltests.exe` -> `0 failed`.
2. `probe/downgrade534_probe.ps1 -Iss setup\tandemcommander.iss -Result <file>` through `tools\run_on_hidden_desktop.ps1` -> `TOTAL: 0 FAIL`.
3. `probe/notify534_probe.ps1 -Exe <Debug build>` the same way -> `0 FAIL`.
4. `specs/442-update-level-unpacked/probe/level442_probe.ps1` -> 7 PASS (ordinary installations unchanged).
