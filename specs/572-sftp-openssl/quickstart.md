# Checks of feature 572

Needs Python with `paramiko` / `cryptography`; the last three also Docker with the image `tandem-sftp-test` (`specs/051-fix-sftp-keyauth-hang/quickstart.md`).

| Check | Command | Expected |
|---|---|---|
| sources of OpenSSL | `python tools/openssl/import_openssl.py <openssl-3.5.10.tar.gz> --check` | equal, exit 0 |
| hostile server | `src\plugins\sftp\test\run_hostile_packets.cmd` | every row passes |
| ... with other MACs | the same with `"" "" hmac-sha2-256-etm@openssh.com`, then `hmac-sha2-512-etm@openssh.com` | every row passes |
| CVE-2026-66032 | `src\plugins\sftp\test\run_hostile_open.cmd` | 8 / 8 |
| key files, pure rules | `src\plugins\sftp\test\build_and_run.cmd` | 0 failed |
| algorithms and key files | `set HOSTILE_EXE_OUT=<exe>`, `run_hostile_packets.cmd`, then `python specs/572-sftp-openssl/probe/matrix572.py <exe>` | every row (12 of the first 32 with 0.8.0) |
| what the library reads and keeps | `python specs/572-sftp-openssl/probe/library572.py <Release tree> <its openssl.lib> <exe>` | every row PASS |
| key login | `src\plugins\sftp\test\run_keyauth.cmd` | 7 passed |
| a real OpenSSH | `python specs/564-sftp-etm-macs/probe/openssh564.py --mb 20` | every row passes |
| the program itself | `specs/572-sftp-openssl/probe/sftp572_probe.ps1` on the hidden desktop | every row PASS |
