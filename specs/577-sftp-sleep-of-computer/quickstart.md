# Checks of feature 577

| Check | Command | Expected |
|---|---|---|
| hostile server, four runs | `src\plugins\sftp\test\run_hostile_packets.cmd`; with `"" hmac-sha2-256-etm@openssh.com`; with `"" hmac-sha2-512-etm@openssh.com`; `memory` | every row passes; the new ones: `sleep-` |
| the exchanges of point 2 | `probe/sftp577_probe.ps1` on the hidden desktop (its header says how; needs Python with `paramiko`, no Docker) | every row PASS |
| the probes before | `sftp575_probe.ps1`, `sftp576_probe.ps1` | every row PASS |
| build | `build.cmd full`, `check_encoding.py --strict`, `saltests` | pass |
