# Quickstart: validating 529

Prerequisites: the Debug x64 build (`.\build.cmd` in PowerShell from the repository root), Python
(the loopback FTP server `specs/385-ftp-path-name-rule/probe/ftpmini385.py`). Probes run on the
hidden desktop and back up / restore `HKCU\Software\Tandem Commander`; the FTP probe sets the
plug-in to **passive mode** and uses only `127.0.0.1` (never active mode: firewall prompts).

```powershell
# unit rules
& "build\tandemcommander\Debug_x64\saltests\saltests.exe"          # last line: 0 failed

# FTP: download / upload / move with a local folder of 300, 900 and 3,000 units, View, edges
powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\529-ftp-local-long-paths\probe\result_ftp_after.txt `
  -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\529-ftp-local-long-paths\probe\ftp529_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Expect after"

# Batch Rename: long new names, subfolders, manual lines, regex, patterns, long panel folder
powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\529-ftp-local-long-paths\probe\result_ren_after.txt `
  -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\529-ftp-local-long-paths\probe\ren529_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Expect after"
```

Expected after the fix:

- FTP: every DOWN / UP / MOVEUP row PASS for A300, C900, A3000; LISTEN 0 sockets; EDGE-FIT copied,
  EDGE-OVER refused with nothing created; END without unfinished operations. VIEW stays FAIL
  (out of scope, R10 - an Inbox item).
- Batch Rename: every row PASS, including re-deep (an error box, the program alive), man-wrap
  (a line longer than 1,024 units renamed whole), pat-long / pat-replace (patterns of 600+ units
  used and kept in the history), root-deep (the dialog opens in a 300-unit folder), deep rows
  (1,030 levels walked).
- Regressions: the probes of 215 (FTP) and 199 / 206 / 207 / 209 / 210 / 254 (Renamer) green.
