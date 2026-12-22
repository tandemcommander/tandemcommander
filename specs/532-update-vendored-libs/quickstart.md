# Quickstart - 532

1. `.\build.cmd full` -> `BUILD SUCCEEDED`.
2. `python tools\check_vendored_versions.py` -> `TOTAL: 0`.
3. `saltests.exe` -> `0 failed`.
4. `src\plugins\sftp\test\run_hostile_open.cmd` -> 8 / 8; `build_and_run.cmd` -> 0 failed.
5. `probe\gdrive532_probe.ps1` through `tools\run_on_hidden_desktop.ps1` -> FAIL 0.
6. The regressions named in `fix-log.md` (531, 258, 475, 484, a ZIP probe) -> as before.
