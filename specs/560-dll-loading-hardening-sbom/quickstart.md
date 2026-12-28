# Quickstart

1. `build.cmd` ; `saltests.exe` ; `python tools/test_check_dll_loads.py` ; `python tools/test_check_binary_hardening.py` ; `python tools/sbom/test_sbom.py`
2. In a build folder of its own (`OPENSAL_BUILD_DIR`): `build.cmd full release portable`; the check of the protections is part of it.
3. Hidden desktop: `probe/plant560_probe.py` (planted libraries: 0 loaded) and `probe/helpers560_probe.py` (helper of each plug-in).
4. `python tools/sbom/sbom.py generate --version 0.7.0 --out x.json` ; `... cve`.
