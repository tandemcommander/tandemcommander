# Quickstart - validating 478

Prerequisites: `build.cmd` (Debug x64) succeeded; Python 3 on PATH; no `tandemcommander.exe` running.

1. Unit rules (PowerShell, repository root):
   `& "build\tandemcommander\Debug_x64\saltests\saltests.exe"` -> `saltests: <n> checks, 0 failed`
   (includes `TestArcNames478`).
2. Probe on the hidden desktop:

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\478-gz-stored-name-escape\probe\result_after_run.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\478-gz-stored-name-escape\probe\name478_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label after -OutFile specs\478-gz-stored-name-escape\probe\result_after.txt"
   ```

   Expected: every row PASS (12 RUN + 12 END), registry restored and identical. Before the fix
   (`result_before.txt`, 89cbd960): 10 RUN rows FAIL - escapes `a/esc478.txt`, streams `a.txt:hid`.
3. Regression probes: `specs/396-tar-dotdot-name/probe/dotdot_probe.ps1`,
   `specs/309-tar-link-members/probe/link309_probe.ps1`, the 306 / 308 probes - all PASS as recorded.
4. Negative control: the plug-in built without the two call sites (or the old `tar.spl`) fails the
   10 rows again.
