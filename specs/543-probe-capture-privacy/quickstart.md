# Quickstart - 543

1. `python tools/check_probe_captures.py` -> `TOTAL: 0 finding(s)`; `python tools/test_check_probe_captures.py` -> OK.
2. Hidden desktop: `powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\543-probe-capture-privacy\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\543-probe-capture-privacy\probe\capture543_probe.ps1"` -> every row PASS; the control rows show the leak without the helper.
3. `python specs/543-probe-capture-privacy/probe/mask543.py --check` -> 0 unmasked.
4. `python tools/check_probe_captures.py --images <files>` -> pictures with a many-coloured frame are listed.
