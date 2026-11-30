# Quickstart - validating 434

Prerequisites: Python, VS2022; no device needed (Debug simulated device).

1. `.\build.cmd` -> `BUILD SUCCEEDED`; `& build\tandemcommander\Debug_x64\saltests\saltests.exe` ->
   `saltests: <n> checks, 0 failed` (the `SalWpdAfterFailedListing` checks included).
2. `.\build.cmd portable` -> `BUILD SUCCEEDED` (the probe runs a copy of the portable edition).
3. On the hidden desktop:

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\434-portables-unlistable-hang\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\433-portables-file-ops\probe\wpd433_probe.ps1 -Exe build\tandemcommander\Debug_x64_portable\tandemcommander.exe -Portable -Label after"
   ```

   Expected: `LIST-FAIL END PASS` (WM_NULL True), `LIST-FAIL RUN PASS` (one error box of the plug-in,
   the panel in the parent folder), every other row PASS, `REGISTRY CHECK PASS`.
4. Negative control: the same with `-Only LIST-FAIL` on the build of `main` -> `LIST-FAIL END FAIL`.
5. Guard: `-Portable` with `build\tandemcommander\Debug_x64\tandemcommander.exe` -> `REFUSED`, exit 97,
   nothing started.
