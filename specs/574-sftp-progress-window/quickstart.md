# Checks of feature 574

Rows marked D need Docker with the image `tandem-sftp-test` (`specs/051-fix-sftp-keyauth-hang/quickstart.md`).

| Check | Command | Expected |
|---|---|---|
| counting | `saltests.exe` | 0 failed |
| link, hostile server | `src\plugins\sftp\test\run_hostile_packets.cmd` | every row passes |
| plug-in rules | `src\plugins\sftp\test\build_and_run.cmd` | every row passes |
| texts fit | `python tools/test_translate_fit.py` | passes |
| D the window in the program | `specs/574-sftp-progress-window/probe/sftp574_probe.ps1` on the hidden desktop | every row PASS |
| D cancel, time-out, replacing | `specs/573-sftp-libssh/probe/sftp573_probe.ps1` on the hidden desktop | every row PASS |
| D speed | `sftp574_probe.ps1 -Speed <program before the change>` | every row at least 90 % |
