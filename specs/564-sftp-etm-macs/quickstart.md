# Quickstart: checking feature 564

1. `src\plugins\sftp\test\run_hostile_packets.cmd` - every row PASS; then the same with one MAC only:
   `run_hostile_packets.cmd "" "" hmac-sha2-256-etm@openssh.com` and `... hmac-sha2-512-etm@openssh.com`.
2. `python specs\564-sftp-etm-macs\probe\openssh564.py` (Docker with the image `tandem-sftp-test`) - every leg PASS.
3. `build.cmd portable`, copy the result, then `probe\sftp564_probe.ps1` on the hidden desktop - the panel shows the folder of the server of the issue; the build before shows the message.
4. `run_hostile_open.cmd`, `run_keyauth.cmd`, `build_and_run.cmd` - as before.
