# Checks of feature 578

| Check | Command | Expected |
|---|---|---|
| the rule of the answers | `src\plugins\sftp\test\build_and_run.cmd` | 0 failed |
| the question and the sleep | `probe/sftp578_probe.ps1` on the hidden desktop (its header says how; needs Python with `paramiko`, no Docker) | every row PASS |
| the probes before | `sftp575_probe.ps1`, `sftp576_probe.ps1`, `sftp577_probe.ps1` | every row PASS |
| texts | `tools/test_translate_fit.py`, `python -m translate.slt --verify` | pass |
| build | `build.cmd full`, `check_encoding.py --strict`, `saltests` | pass |
