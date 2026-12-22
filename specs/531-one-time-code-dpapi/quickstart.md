# Quickstart - 531

Prerequisites: a Debug build, Python with `paramiko` and `cryptography`, no running Tandem Commander.

```powershell
& build\tandemcommander\Debug_x64\saltests\saltests.exe
.\tools\run_on_hidden_desktop.ps1 ... specs\531-one-time-code-dpapi\probe\otp531_probe.ps1   # -Only <row,row>
python specs\531-one-time-code-dpapi\probe\vault531.py
```

Expected: `0 failed`; every probe row PASS (before: OTP, CODEFIRST, KEY and PWOTP fail, `probe/result_before.txt`).
Rows: SFTP logins PLAIN ... LONG, vault V-SCR ... V-FTP; formats in [contracts](contracts/).
