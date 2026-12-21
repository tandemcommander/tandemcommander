# Quickstart - validating 518

1. `.\build.cmd full` -> `BUILD SUCCEEDED`; `saltests.exe` -> `saltests: <n> checks, 0 failed`
   (`TestPathFits518`, `TestShellDelete518`).
2. Probe on the hidden desktop (backs up and restores the program's registry key, removes its own
   Recycle Bin entries by their original path):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\518-path-length-recycle-bin\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\518-path-length-recycle-bin\probe\rb518_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"
   ```

   Rows: a file in a 140-character / 270-byte folder (Recycle Bin), short + 320-unit file + folder
   holding a 320-unit file + short (question; No: nothing destroyed, shorts in the bin; Yes: long ones
   gone, shorts in the bin), masks mode with a deep matching file (error box, file kept), a locked file
   (report names it), Find window Delete (report, list).
3. Negative control: the same probe against `main`'s build -> the before rows fail (refusal by bytes,
   destroyed items, no report).
