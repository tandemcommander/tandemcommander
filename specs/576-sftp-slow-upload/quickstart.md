# Checks of feature 576

| Check | Command | Expected |
|---|---|---|
| hostile server, four runs | `src\plugins\sftp\test\run_hostile_packets.cmd`; with `"" hmac-sha2-256-etm@openssh.com`; with `"" hmac-sha2-512-etm@openssh.com`; `memory` | every row passes |
| pure rules | `src\plugins\sftp\test\build_and_run.cmd`, `saltests.exe` | 0 failed |
| the exchanges of points 3-6 | `probe/sftp576_probe.ps1` on the hidden desktop (its header says how; needs Python with `paramiko`, no Docker) | every row PASS |
| the probes before | `quickstart.md` of 573, 574 and 575 | every row PASS, speed within 10 % |
