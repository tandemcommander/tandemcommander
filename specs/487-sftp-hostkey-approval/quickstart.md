# Quickstart - validating 487

Prerequisites: Python with paramiko (5.0.0 used), a Debug x64 build.

1. `.\build.cmd` -> `BUILD SUCCEEDED`.
2. `& "build\tandemcommander\Debug_x64\saltests\saltests.exe"` -> `saltests: <n> checks, 0 failed`
   (`TestSshHostKey487`).
3. Probe on the hidden desktop (PowerShell, repository root):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\487-sftp-hostkey-approval\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\487-sftp-hostkey-approval\probe\sftp487_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label after"
   ```

   Expected: every row PASS - SAME-ONCE / SAME-TRUST one dialog and connected; SWAP-ONCE /
   SWAP-TRUST the second dialog shows B (warning variant), no password on B; SWAP-TWICE two dialogs,
   connected, the password on B only after B was approved. Before the fix: SWAP-* FAIL
   (`result_before.txt`, 7 / 3).
