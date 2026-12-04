# Quickstart - validating 450

Prerequisites: a Debug build of the branch (`.\build.cmd`), the build before the change
preserved in `build\tandemcommander\Debug_x64_before450`, Python 3, the WebView2 runtime. Every
GUI run goes through `tools\run_on_hidden_desktop.ps1`; the probes back up and restore the
product's registry key themselves.

1. **Guard and its tests**

   ```text
   python tools/check_webview_settings.py            -> "webview settings: OK", exit 0
   python -m unittest tools/test_check_webview_settings.py -v   -> all OK
   ```

   Negative control: a copy of the tree where `webkeeper.cpp` does not call the helper → exit 1
   (a test case does this).

2. **The defect, before and after** (`probe\f3probe450.ps1`, one engine data folder per run,
   the made-up hosts mapped to a `.local` name that takes several seconds to fail):

   ```text
   probe\run450.cmd before   -> content late (about 2 s) on the views, SmartScreen requests
   probe\run450.cmd after    -> content <= 0.5 s after F3 on every view, no SmartScreen request
   ```

   Each run: 3 Code Viewer views (cold, warm, warm) + 1 Markdown view, keeper on; the same with
   both keepers off; 10 quick views right after start. `netlog450.py` prints one row per view
   (F3 → content in ms) and the SmartScreen request count; PASS/FAIL per scenario.

3. **An older instance at the same time** (`probe\f3pair450.ps1`): the before build starts and
   views a file, the fixed build views files in the same data folder, then the before build
   views again. Expected: no *engine unavailable* dialog in either, content in both.

4. **Regressions**: the probes of 081 (`mdview_probe.ps1`), 262 (`cvtab262_probe.ps1`), 408
   (`copy408_probe.ps1`), 424 (`dpi424_probe.ps1`) and 430 (`reload430_probe.ps1`) on the before
   build and on the fixed build; every row that passed before passes after (fix-log, table).

5. **Keeper warmth and re-arm**: after the last viewer closes the engine keeps running (keeper
   on); after the engine is killed the next view works (both in `f3probe450.ps1`).
