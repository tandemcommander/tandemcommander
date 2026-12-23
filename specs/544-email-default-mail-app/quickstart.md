# Quickstart - 544

1. `build.cmd`, then `build\tandemcommander\Debug_x64\saltests\saltests.exe` (section "mail draft").
2. `build.cmd full release`; build the stand-ins (`probe/build_standins.cmd <folder>`), then
   `probe/mail544_sbx.ps1 -Builds before=<old Release_x64>,after=<new Release_x64> -Out <folder>` (Windows Sandbox, nothing on the host is touched).
3. By a person: Files > Email with the new Outlook, Thunderbird and classic Outlook as the default app.
