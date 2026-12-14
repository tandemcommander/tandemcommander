# Quickstart - validating 482

1. `saltests`: `& "build\tandemcommander\Debug_x64\saltests\saltests.exe"` -> `saltests: <n> checks, 0 failed`
   (`TestDbfLayout482`).
2. ASan harness (no GUI): from `specs/482-dbf-record-bounds/probe`:
   `python make_dbf.py <fx>`; `build_harness.cmd <repo> <out>`; `run_all.ps1 -Exe <out>\harness.exe -Fixtures <fx>`
   -> the 9 crafted files `refused`, the 4 `ok_*` files `opened, reads inside the record`
   (main's dbflib: 7 `ASAN heap-buffer-overflow`).
3. GUI probe on the hidden desktop: `tools\run_on_hidden_desktop.ps1 ... dbv482_probe.ps1 -Exe <build>\...\tandemcommander.exe`
   -> F3 on each crafted file: not opened as a DBF (Properties without "Record size"; shown as text by the CSV
   reader), F3 on each valid file: opened as a DBF; 26 PASS / 0 FAIL, registry restored (main's plug-in: 9 FAIL).
