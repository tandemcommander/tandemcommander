# Quickstart - validating 446

Prerequisites: `build.cmd` (Debug x64), Python, no other `tandemcommander.exe` running.

1. Unit rule: `& "build\tandemcommander\Debug_x64\saltests\saltests.exe"` -> last line
   `saltests: <n> checks, 0 failed` (`TestViewerFindBytes446`).
2. Probe (hidden desktop, registry backed up and restored):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\446-viewer-find-codepage\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\446-viewer-find-codepage\probe\find446_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"
   ```

   Rows (code-page file in the ANSI code page unless said):
   - `seed` - `café au lait`, Select All, Find, OK: nothing asked, Find again pre-fills the same text (found).
   - `typed` - typed `café`: found.
   - `upper` - typed `CAFÉ`, Match case off: found (`café`).
   - `regexp` - regular expression `caf[éí] au`: found (`è` would be refused in 1250 - it is not in that code page).
   - `notcp-plain` - typed `caf ж`: "Cannot find 'caf ж'. It holds characters that the code page this file is shown in cannot show; ..." (its UTF-8 bytes were searched, not found).
   - `notcp-regexp` - regular expression `ж|café`: the same message.
   - `bestfit` - typed `cafā` - a letter the ANSI code page holds only as a best-fit look-alike (1250: `ā` U+0101 -> `a`): the same message, never searched as `cafa`.
   - `u8-word` - UTF-8 file `café`: found (unchanged).
   - `u8late` / `u8late-zhe` - UTF-8 file with 12,400 ASCII bytes before `café au lait` / `zhe жж` (shown as code-page content): typed `café` / `ж` found (review 1, MUST 1).
   - `hex` - hex `63 61 66` on the code-page file: found as before.
3. Regressions: `specs/398-viewer-find-seed/probe/seed398_probe.ps1` (14 / 0 expected, its `legacy`
   row's answer is now "found"), `specs/397-hex-find-quoted/probe/hex397_probe.ps1` (8 / 0).
