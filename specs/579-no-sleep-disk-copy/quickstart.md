# Checks of feature 579

| Check | Command | Expected |
|---|---|---|
| the rule and the request | `saltests.exe` | 0 failed |
| the program | `probe/awake579_probe.ps1` on the hidden desktop (its header says how) | every row PASS |
| build and encoding | `build.cmd`, `tools/check_encoding.py --strict` | pass |
