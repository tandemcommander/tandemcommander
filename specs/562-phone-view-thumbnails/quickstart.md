# Quickstart: 562

1. `build.cmd portable` (Debug) and `saltests`.
2. `powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\562-phone-view-thumbnails\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\562-phone-view-thumbnails\probe\wpd562_probe.ps1 -Exe <build>\tandemcommander\Debug_x64_portable\tandemcommander.exe -Portable"`
   - every row PASS or NOT DRIVEN; the rows are described at the top of the probe.
3. The same with `specs\433-portables-file-ops\probe\wpd433_probe.ps1` - as before the change.
4. The simulated device: [contracts/fake-device.md](contracts/fake-device.md). No probe lists or opens a real device.
