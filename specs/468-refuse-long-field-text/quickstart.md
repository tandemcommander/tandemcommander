# Quickstart - validating 468

1. Build: `.\build.cmd` → `BUILD SUCCEEDED`; `saltests` → `0 failed`.
2. Probe on the hidden desktop (PowerShell, repository root):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\468-refuse-long-field-text\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\468-refuse-long-field-text\probe\ft468_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"
   ```

   Expected: every row PASS -
   - `elb-cjk100-enter` / `-tab` / `-killfocus`: a "too long" message, the in-place edit still open
     with the 100 letters, the User Menu item's name unchanged after Esc and OK;
   - `elb-cjk86-enter`: 86 letters (258 bytes) stored whole, nothing asked;
   - `prefix-cjk34`: the title bar prefix of 34 CJK letters (102 bytes > 99) refused, Configuration
     open, the field keeps the text; `prefix-cjk33` (99 bytes) accepted and kept whole.
3. Negative control: the same probe on the build of `main` (HEAD0) - the `elb-cjk100-*` rows FAIL
   (stored 86 letters, nothing asked), the `prefix-cjk34` row FAILs (accepted, stored cut).
4. 465's `wt_probe.ps1` (plain) keeps its result; 251's `dlg251_probe.ps1` keeps 42 / 0.
