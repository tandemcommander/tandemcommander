# Quickstart - validating 493

1. `build.cmd` → `BUILD SUCCEEDED`; `build\tandemcommander\Debug_x64\saltests\saltests.exe` → 0 failed
   (`TestGitTrustState493`).
2. Probe (hidden desktop, PowerShell):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\493-git-trust-stale\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\493-git-trust-stale\probe\probe493.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"
   ```

   Expected: every row PASS (before: 5 FAIL, `result_before.txt`).
3. Regression: `specs\483-git-hook-name-case\probe\probe483.ps1` 0 FAIL; the trust rows of
   `specs\455-git-client-audit\probe\probe455_a.ps1` as before.
4. Cost: refresh of a repository with submodules, timings before/after in `fix-log.md`.
