# Quickstart - checking 448 tabs-startup-no-jump

Prerequisites: Python on PATH (build), no running `tandemcommander.exe` (the probe refuses otherwise).

1. Build Debug x64 from the repository root: `build.cmd` - must end with *Build succeeded*.
2. Pure rule: `build\tandemcommander\Debug_x64\saltests\saltests.exe` - `0 failed`; the
   `SalTabTakeStartLocation` checks are among them.
3. Encoding guard: `python tools/check_encoding.py --strict` - `TOTAL: 0`.
4. GUI probe on the hidden desktop (registry exported first, restored and verified by hash):

   ```text
   powershell -NoProfile -ExecutionPolicy Bypass -File tools\run_on_hidden_desktop.ps1 -Log %TEMP%\tc448_log.txt ^
     -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\448-tabs-startup-no-jump\probe\startup448_probe.ps1 -Exe <repo>\build\tandemcommander\Debug_x64\tandemcommander.exe -Repo <repo> -OutFile specs\448-tabs-startup-no-jump\probe\result_after.txt"
   ```

   Expected after the fix: every row `PASS`; for each tabs-on start `strips shown #a,#b ... before main:
   True` and `tops: 0`; tabs off `count 0`, `tops: 0`; `registry restored+identical: True`.
   Negative control: the same probe on the build before the change (`-Exe build\pre448\Debug_x64\...`)
   fails every tabs-on start case (strips after the main window, tops moved by the strip's height) and
   passes J and L (`probe/result_before.txt`).
5. By a person (cannot be driven on the hidden desktop): start the Release build with tabs on, at 100 %
   and at another display scaling - the window appears with the tab strips and nothing moves.
