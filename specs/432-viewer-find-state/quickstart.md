# Quickstart - validating 432

Prerequisites: `build.cmd` (Debug x64) succeeded; nothing else of Tandem Commander running.

1. Pure rules: `build\tandemcommander\Debug_x64\saltests\saltests.exe` → `0 failed`
   (`TestViewerFind432`: flags, read / write fit, the 200-byte limit, lone surrogate).
2. Probe on the hidden desktop (PowerShell, repository root):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\432-viewer-find-state\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\432-viewer-find-state\probe\cvfind432_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label after"
   ```

   Every row PASS (rows and expectations: the probe's header). Before the change the same probe
   gives `result_before.txt`.
3. By hand (person): Find Files with *Containing* a word, F3 on a found text file, F3 → the first
   match is highlighted; Ctrl+F → the word is selected, typing replaces it.
