# Checks of feature 575

| Check | Command | Expected |
|---|---|---|
| the library is the release and the patches | `python -I tools/libssh/import_libssh.py <libssh-0.12.2.tar.xz> --check` | 0 differences |
| hostile server, four runs | `src\plugins\sftp\test\run_hostile_packets.cmd`; with `"" hmac-sha2-256-etm@openssh.com`; with `"" hmac-sha2-512-etm@openssh.com`; `memory` | every row passes |
| pure rules | `src\plugins\sftp\test\build_and_run.cmd`, `saltests.exe` | 0 failed |
| the program with a server that misbehaves | `probe/sftp575_probe.ps1` on the hidden desktop (needs Python with `paramiko`, no Docker) | every row PASS |
| the probes before | `quickstart.md` of 573 and 574 | every row PASS, speed within 10 % |
| texts | `python tools/test_translate_fit.py`, `slt --verify`, `build.cmd full` | pass |
