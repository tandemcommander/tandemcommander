# Quickstart - validating 431-shift-f6-bottom-bar

Prerequisites: `build.cmd full` succeeded; no `tandemcommander.exe` running.

1. Unit rule: `build\tandemcommander\Debug_x64\saltests\saltests.exe` -> `saltests: <n> checks, 0 failed`
   (includes `TestBottomBarLabel431`).
2. Probe (PowerShell, repository root):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\431-shift-f6-bottom-bar\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\431-shift-f6-bottom-bar\probe\btb431_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label after -PngDir specs\431-shift-f6-bottom-bar\probe\captures"
   ```

   Expected: every row PASS (MAP, NORMAL-F6, LAYER, S-F6-TEXT, S-F2, S-F6-ON, S-F6-CLICK, S-F6-UPDIR,
   S-F6-ARC, RELEASED); registry restored and identical. On `main` (2e6ecaa0): S-F6-TEXT, S-F6-ON,
   S-F6-CLICK FAIL.
3. Icon sets: `python tools\brand\fluent-icons\check_iconset.py` -> unchanged count of buttons with an image.
4. Labels: every field of 10400-10408 in the eight enabled `.slt` ends on a whole character after
   `SalBottomBarLabelLen`; the new F6 labels are <= 15 bytes (fix-log scan).
5. By hand (release checklist): hold Shift on a real keyboard - F6 reads *RenInPlace*, click opens the
   in-place edit; in an FTP/SFTP panel the button follows the Files menu entry.
