# Quickstart - 505-uniso-hfs-listed-track

Prerequisites: WSL Ubuntu (the seeds fetch xorriso / genisoimage without root into the home folder),
Python 3, a Debug build (`.\build.cmd`).

1. Unit rule: `build\tandemcommander\Debug_x64\saltests\saltests.exe` -> `saltests: <n> checks, 0 failed`
   (`TestIsoReadTrack_505`).
2. Probe (PowerShell, repository root):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\505-uniso-hfs-listed-track\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\505-uniso-hfs-listed-track\probe\iso505_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label after"
   ```

   Expected: `Rows: PASS 18, FAIL 0` (9 RUN rows + 9 END rows); the registry restored and identical.
3. Negative control: the same probe with the plug-in built from `main` before the change -> the 7 defect
   RUN rows FAIL (as `probe/result_before.txt`).
4. Regression probes: `research.md` R4, each `-> regress_<NNN>.txt`, no row that passed before fails.
