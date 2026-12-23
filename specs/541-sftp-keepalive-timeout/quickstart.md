# Quickstart: 541-sftp-keepalive-timeout

Needs Visual Studio 2022 and Python with `cryptography`. From the repository root, in PowerShell:

    .\src\plugins\sftp\test\run_hostile_packets.cmd                      all rows pass, exit 0
    .\src\plugins\sftp\test\run_hostile_packets.cmd <folder> ka-         another libssh2 tree: the negative control
    .\src\plugins\sftp\test\run_hostile_open.cmd                         8 of 8
    .\src\plugins\sftp\test\run_keyauth.cmd                              7 of 7

By hand: SFTP settings with keepalive 5 s and operation time-out 30 s; open a folder on a server that needs 10 s for it.
