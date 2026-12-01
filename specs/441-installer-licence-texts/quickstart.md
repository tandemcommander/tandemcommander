# Quickstart - verifying feature 441

Prerequisites: a Release tree (`build\tandemcommander\Release_x64`, e.g. `build.cmd full release`),
Inno Setup 7, Python.

1. Probe (PowerShell, repository root):

   ```text
   powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\441-installer-licence-texts\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\441-installer-licence-texts\probe\installer_licence_probe.ps1 -Label after"
   ```

   Expected: every row PASS, `SUMMARY after: 0 FAIL`.
2. Negative control: the script of `main` before the fix (`git show 9ea05478:setup/tandemcommander.iss`
   into a file under `%TEMP%`, passed as `-Iss`): L1 and L2 FAIL.
3. Portable ZIP unchanged: `python tools/portable/make_portable_zip.py <portable tree> <out.zip>` and
   `python specs/428-portable-build/probe/zip_check.py <out.zip>` -> `ZIP CHECK: PASS`, the same licence
   entries as before.
4. The real installer: `setup\build_setup.cmd` -> compiles (the maintainer's release build installs it).
