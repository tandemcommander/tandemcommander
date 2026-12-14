# Quickstart - validating feature 477

Prerequisites: Python with paramiko, a Debug x64 build (`.\build.cmd`).

1. `& "build\tandemcommander\Debug_x64\saltests\saltests.exe"` → `saltests: <n> checks, 0 failed`
   (the checks of `TestCacheTmpName477` among them).
2. The probe on the hidden desktop (PowerShell, repository root):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\477-sftp-view-cache-escape\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\477-sftp-view-cache-escape\probe\sftp477_probe.ps1 -Label after -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"
   ```

   Expected: CTL, ESC, VICTIM, DEEP all `ROW PASS`, every `END PASS`, registry restored+identical.
   Before the fix (`result_before.txt`): ESC, VICTIM, DEEP FAIL.
