# Quickstart - 550

1. `.\build.cmd full`, then `build\tandemcommander\Debug_x64\saltests\saltests.exe`: 0 failed.
2. Probes, each through `tools\run_on_hidden_desktop.ps1`, against the build before and the build after:
   - `probe\btn550.ps1`: buttons of real dialogs of the program in every state, corners against [data-model.md](data-model.md); all other pixels as before.
   - `probe\ftp550.ps1`: both wait windows with a local FTP server that answers slowly: no light pixel, all texts.
   - `probe\panel550.ps1`: panel in Dark and Default, every view, states, change of the theme, archive, times of painting.
3. A person looks at the program in Dark on a real scaled monitor (release checklist).
