# Quickstart: 495 session IPC trust

1. `build.cmd` → `BUILD SUCCEEDED`; `build\tandemcommander\Debug_x64\saltests\saltests.exe` →
   `0 failed` (rules `ipcobj495`).
2. Hidden-desktop probe (PowerShell, repository root):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\495-session-ipc-trust\probe\result_after.log -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\495-session-ipc-trust\probe\ipcsquat_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Naming new -Label after -OutFile specs\495-session-ipc-trust\probe\result_after.txt"
   ```

   Expected: every row PASS (before, with `-Naming old` at ab6b8830: DESC, COUNTSTART,
   COUNTTASKS, SMALL, SQUATLOW, HOLD, PASTE fail; BREAKCTL, ACTIVATE pass).
3. Person check (release checklist): an elevated copy and a normal copy run together; from the
   normal side the elevated copy's objects cannot be opened for writing, the Tasks dialog of each
   lists only its own class, and breaking/ending the elevated copy from a normal program fails.
