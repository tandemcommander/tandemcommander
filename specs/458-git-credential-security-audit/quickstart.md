# Quickstart - validating 458

Prerequisites: a Debug build (`build.cmd`), Python with `paramiko` (the R5 SSH server), Git for
Windows 2.51.

1. Pure rules: `build\tandemcommander\Debug_x64\saltests\saltests.exe` -> `0 failed`
   (`git458_tests.inc` rows).
2. Empty SSH passwords: start `evidence/R5/sshsrv.py`, run `evidence/R5/t2_lazyfetch.sh` with the
   plug-in's new environment (batch mode for write runs) -> the server log shows 0 attempts
   (before: 6 and 78).
3. Write step not killed: `evidence/R8/killwrite.ps1` with the refusal rule -> no `index.lock`.
4. Channel: `probe/chan458.exe` (from `evidence/R1/r1.cpp`): Low-IL open refused, 0 workers
   after stop with stalled clients.
5. Store: `probe/store458.exe` (from `evidence/R2/store.cpp`, re-extracted from the fixed
   `gccred.cpp`): scenarios S2-S6 pass; R2-2 adoption rows pass.
6. GUI: `tools/run_on_hidden_desktop.ps1 ... probe/probe458.ps1` (slow helper, thread-modal
   question, clone close / cancel, Sign In button resize, memory scan) and the 457 probes
   `signin.ps1`, `rm_askpass.ps1` -> every row PASS or NOT DRIVEN with a reason.
