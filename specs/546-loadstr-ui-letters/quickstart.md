# Quickstart - 546

1. `build.cmd full portable`, `build.cmd full` -> BUILD SUCCEEDED; the checks `check_cp_calls.py`, `check_cp_texts.py` print 0 findings.
2. `saltests` -> 0 failed (`TestTexts546`).
3. Letters outside 1250: `patch_slg.py` (527) and `probe/mkfix546.py dialogs` on a copy of the portable tree, `probe/ui546_probe.ps1` on the hidden desktop -> no `?` in a text.
4. Code pages 1250 and 1252 in Windows Sandbox: `probe/sbx546.ps1`, then `probe/same546.py` -> texts equal.
5. Negative controls: `check_cp_texts.py --negative-control`; the probe on the build before.
6. An older plug-in: the `svcprobe` of 527 -> 0 different.
