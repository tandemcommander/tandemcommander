# Quickstart - validating feature 473

Prerequisites: Debug x64 build (`.\build.cmd`), no `tandemcommander.exe` running (the probe
refuses otherwise: it holds the configuration lock).

1. Unit rules: `& "build\tandemcommander\Debug_x64\saltests\saltests.exe"` -> `0 failed`
   (checks of `salcfglock.h`, `TestCfgLock473`).
2. Probe on the hidden desktop (PowerShell, repository root):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\473-user-namespace-mutexes\probe\result_after.log -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\473-user-namespace-mutexes\probe\mutexsquat_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label after -OutFile specs\473-user-namespace-mutexes\probe\result_after.txt"
   ```

   Expected: every row PASS (CTL with the namespace objects present; LOADSAVE main window shown;
   FIRST TEMP question shown; LEGACY saved to Settings; TIMEOUT box then main window; NSFOREIGN
   refused 5). The same probe on the 0.6.0 tree: LOADSAVE, FIRST, LEGACY, TIMEOUT and CTL fail
   (`result_before.txt`).
3. Person checks (release checklist): two sessions of one user on an RDS host share the lock and
   the first-instance mark; an elevated and a normal copy run together without the box.
