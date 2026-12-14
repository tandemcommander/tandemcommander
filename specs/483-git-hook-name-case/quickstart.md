# Quickstart - validating 483

1. Build: `.\build.cmd` → `BUILD SUCCEEDED`.
2. Rules: `& build\tandemcommander\Debug_x64\saltests\saltests.exe` → `saltests: <n> checks, 0 failed`;
   the 483 rows are those of [contracts/hook-name-rule.md](contracts/hook-name-rule.md).
3. Probe on the hidden desktop (PowerShell, repository root):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\483-git-hook-name-case\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\483-git-hook-name-case\probe\probe483.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"
   ```

   Rows: a lower-case hook asks (control), `Post-Checkout` asks and lists it, `PRE-COMMIT.EXE` asks,
   sample files only (incl. `.SAMPLE`) do not ask; the registry is restored.
