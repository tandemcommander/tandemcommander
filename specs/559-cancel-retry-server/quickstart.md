# Quickstart: checks of 559-cancel-retry-server

Data only below `%TEMP%\tc559`; removed after each step.

1. `.\build.cmd`, then `build\tandemcommander\Debug_x64\saltests\saltests.exe` → `0 failed`.
2. `probe/run_probe.ps1 -Probe …\clean559_probe.ps1`: DOC-L/N, OTHERPROG, SWAPNEW, PLAIN, USERDIR, TWICE → PASS.
3. `probe/run_probe.ps1 -Probe …\freeze559_probe.ps1`: F (silence, *Cancel*), B (server back in time), Q (closing) → PASS.
4. `specs/558-mark-target-only/probe/mark558_probe.ps1` (NEW rows adapted) → 0 FAIL, gap below 0.5 s.
5. Undelete with a write error and *Retry* → the same bytes as without it.
