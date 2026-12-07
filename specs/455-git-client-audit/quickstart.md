# Quickstart - proving 455

All commands from the repository root. PowerShell for the build, saltests and probes.

1. Build: `.\build.cmd full` → `BUILD SUCCEEDED` (strings changed: language modules too).
2. Pure rules: `& "build\tandemcommander\Debug_x64\saltests\saltests.exe"` → last line
   `saltests: <n> checks, 0 failed`; the 455 checks are `TestGit*455` in
   `src/saltests/git455_tests.inc`.
3. The plug-in end to end (hidden desktop; refuses while Tandem Commander runs):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\455-git-client-audit\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\455-git-client-audit\probe\probe455.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"
   ```

   Fixtures under `C:\tc455_probe` (outside the user profile, which is itself a Git work tree);
   the probe backs up and restores the program's registry key and neutralizes the saved tabs.
   Every row PASS, or NOT DRIVEN with the reason.
4. Negative control: the same probe with `-Exe` of a build tree whose `plugins\gitclient\`
   holds the plug-in built from `e71249a0` (`git worktree add` + MSBuild of the gitclient
   project only) → the rows of the fixed findings FAIL (`result_before.txt`).
5. Regression: the probes of 449 (`probe_i1..i4.ps1`), 451 (`probe451.ps1`), 452
   (`probe452.ps1`) and `specs/452-git-client-new-tab-panel/probe/inventory.py` → green.
