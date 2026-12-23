# Quickstart

1. `src\plugins\sftp\test\run_hostile_packets.cmd` - every row PASS, exit 0.
2. The same with the folder of an unpatched libssh2 1.11.1 as the argument - the negative control: rows fail, exit 1.
3. `run_hostile_open.cmd` - 8 of 8; `run_keyauth.cmd` (the test server's container is needed) - 7 passed.
4. `build.cmd`, then connect to a real server: list, view, copy both ways, rename, delete.
