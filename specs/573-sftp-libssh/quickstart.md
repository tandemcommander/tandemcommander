# Checks of feature 573

Needs Python with `paramiko` / `cryptography`; rows marked D also Docker with the images `tandem-sftp-test` (`specs/051-fix-sftp-keyauth-hang/quickstart.md`) and
`tandem-sftp-test-10` (`docker build -t tandem-sftp-test-10 specs/573-sftp-libssh/probe`).

| Check | Command | Expected |
|---|---|---|
| the library is the release and the patches | `python -I tools/libssh/import_libssh.py <libssh-0.12.2.tar.xz> --check` | 0 differences |
| hostile server | `src\plugins\sftp\test\run_hostile_packets.cmd` | every row passes |
| ... with other MACs | the same with `"" hmac-sha2-256-etm@openssh.com`, then `"" hmac-sha2-512-etm@openssh.com` | every row passes |
| ... without memory | `run_hostile_packets.cmd memory` | every row passes |
| CVE-2026-66032, key login, pure rules | `run_hostile_open.cmd`, `run_keyauth.cmd`, `build_and_run.cmd` | every row passes |
| algorithms and key files | `set HOSTILE_EXE_OUT=<exe>`, `run_hostile_packets.cmd`, `python specs/572-sftp-openssl/probe/matrix572.py <exe>` | 50 of 50 |
| D threads, steps, stop, slow line, 1,500 exchanges | `set LINK_LOAD_EXE_OUT=<exe>`, `run_link_load.cmd`, `python specs/573-sftp-libssh/probe/openssh573.py <exe>` | every row passes |
| D a real OpenSSH, every algorithm | `python specs/564-sftp-etm-macs/probe/openssh564.py --mb 20` | every row passes |
| what the library reads | `python specs/573-sftp-libssh/probe/library573.py <Release tree> <exe>` | every row PASS |
| the program itself | `specs/573-sftp-libssh/probe/sftp573_probe.ps1` on the hidden desktop | every row PASS |
