# Quickstart: validate 514

1. `build.cmd full` → `BUILD SUCCEEDED`.
2. `build\tandemcommander\Debug_x64\saltests\saltests.exe` → `0 failed`.
3. `probe\build_harness.cmd <repository root> <output folder>`, then in the output folder:
   - `diskmap_nomem_harness.exe fill 6000000` → `heap intact`, exit 0 (before: exit `0xC0000374`);
   - `diskmap_nomem_harness.exe all <new folder>` → 0 crashes, 0 other defects (before: 50).
4. The GUI probe through `tools\run_on_hidden_desktop.ps1` (see its header) → every row PASS.
