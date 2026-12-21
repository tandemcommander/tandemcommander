# Quickstart - validating feature 522

1. `python tools/check_encoding.py --plugins --strict` -> `SHIPPED: 0 finding(s)`, exit 0; off plug-ins
   still listed as `[report only]`.
2. Negative control: add `ListView_SetItemText(h, 0, 0, fileName);` to a compiled DB Viewer source in a
   copy of the tree (or use `check_encoding.py --self-test-plugins`) -> exit 1, the line tagged
   `[shipped]`; the same line in `src/plugins/unmime/` -> exit 0.
3. `.\build.cmd` -> `BUILD SUCCEEDED`.
4. `saltests` -> `0 failed` (feature 522 checks: `splnameread.h`, `fieldlen.h`, HFS+ conversion).
5. Probe: `tools\run_on_hidden_desktop.ps1 ... specs\522-plugin-encoding-strict\probe\enc522_probe.ps1`
   -> every row PASS (HFS+, Joliet, TAR unpack names; Renamer preview cells; DB Viewer length cell).
