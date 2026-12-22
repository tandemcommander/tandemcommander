# Quickstart - checks of 527

1. `probe/build_svcprobe.ps1 -Sdk old` (SDK of 8e30da73b) and `-Sdk new` -> `svcold.spl`, `svcnew.spl`.
2. Copy the portable Debug tree below `%TEMP%`, in one copy run `probe/patch_slg.py` on the language modules.
3. `probe/svc_probe.py run` for each language through `tools\run_on_hidden_desktop.ps1`; `compare` with `probe/before/` -> 0 different.
4. The lines of `svcnew.spl` for the new services: every row PASS (`probe/svcnew.inc` checks them itself).
5. `python tools/check_plugin_services.py` -> 0 findings; `--self-test` passes; a call put back fails.
6. `saltests` -> 0 failed. Per plug-in: the GUI rows of `probe/` with the patched languages.
