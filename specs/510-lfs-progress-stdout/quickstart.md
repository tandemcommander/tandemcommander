# Quickstart - validating 510

1. Unit rules: `build.cmd`, then `build\tandemcommander\Debug_x64\saltests\saltests.exe` -> `0 failed`
   (`TestGit510`: the three measured LFS lines from stdout accepted with phase / percent / counts;
   "Fix: 12", "Counting objects: 3", "remote: Downloading LFS objects: 1% (1/2)", free text after
   the counter, "3 local objects, 3 retained, done." refused on stdout; stderr unchanged; the bar
   fed with an LFS phase starts at 0 % and follows the percent).
2. GUI probe (hidden desktop, PowerShell):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\510-lfs-progress-stdout\probe\result_<label>.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\510-lfs-progress-stdout\probe\probe510.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Tag _<label>"
   ```

   Rows:
   - **L1** *Fetch LFS Content* with the throttled agent: phase samples after the first meter line
     read *Downloading Git LFS files*, none the connecting text; the bar shows a value; the detail
     shows "n of m"-style counts. Before the fix: the connecting text (negative control).
   - **L2** *Checkout LFS Files* afterwards: the files are real content (not pointers); the phase
     seen (if sampled) is *Checking out Git LFS files*, never *Working...* after a meter line.
   - **EXIT / BUGRPT / REGISTRY** as in the area's probes.
3. Translations: `slt --verify` round-trip byte-exact; `build.cmd full` succeeds.
