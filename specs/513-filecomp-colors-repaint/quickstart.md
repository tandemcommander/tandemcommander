# Quickstart - validating 513

Prerequisites: `build.cmd` (Debug x64), no normal-edition `tandemcommander.exe` running.

```powershell
powershell -File tools\run_on_hidden_desktop.ps1 -WaitSeconds 1200 -Log specs\513-filecomp-colors-repaint\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\513-filecomp-colors-repaint\probe\fccolors_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Repo . -Label after -BeforeLabel before2"
```

Expected (rows in `probe/result_after_rows.txt`):

- DARK and DEFAULT: `FC-IDLE-*`, `FC-REPAINT-*`, `FC-CONTENT-*`, `FC-ITEMS`, `FC-ALIVE` PASS;
  `FC-SPEED-*` PASS against the before run; `FC-SAME-*` (Default captures) PASS;
  `FC-CRASH` PASS (no new crash report).
- Registry restored and identical.
