# Quickstart: checking the feature

1. `python tools/check_help_ways.py` -> `TOTAL: 0`; `python tools/test_check_help_ways.py` -> OK (every kind of place is refused).
2. `python specs/548-remove-help-buttons/probe/dlgdiff548.py <old tree> <new tree>` -> every dialog of every language: only Help gone.
3. `powershell -File tools\run_on_hidden_desktop.ps1 -Log <log> -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File
   specs\548-remove-help-buttons\probe\help548_probe.ps1 -Exe <exe>"` -> 0 FAIL (the program must not run).
