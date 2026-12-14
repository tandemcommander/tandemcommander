# Quickstart - validating 488-rpm-cpio-bounds

1. Build: `.\build.cmd` (PowerShell, repository root) -> `BUILD SUCCEEDED`.
2. Rules: `& "build\tandemcommander\Debug_x64\saltests\saltests.exe"` -> `saltests: <n> checks, 0 failed` (TestRpmBounds488).
3. Probe (hidden desktop):
   `powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\488-rpm-cpio-bounds\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\488-rpm-cpio-bounds\probe\rpm488_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"`
   -> every row PASS (before: 32 FAIL, see `probe/result_before.txt`).
4. Regression probes of the area (cpio / rpm): `specs/395-cpio-solo-empty-name/probe/cpiosolo_probe.ps1`, `specs/393-cpio-long-name/probe/cpio393_probe.ps1` -> 0 FAIL.
