# Quickstart - validating 443

1. `python tools/check_portable_regsites.py` -> `OK (<33 + plug-in sites> classified sites)`, exit 0.
2. `python -m unittest tools/test_check_portable_regsites.py -v` -> all tests OK.
3. Negative control: `NEG_CHECK=<copy of the f257310a script> python -m unittest ...` (see the test's
   docstring) -> the plug-in and header cases FAIL.
4. Manual: put an unmarked `RegCreateKeyExW(HKEY_CURRENT_USER, ...)` into any plug-in `.cpp`:
   `build.cmd` stops with "Portable registry-site check FAILED" and names the line; remove it.
5. `build.cmd` -> `BUILD SUCCEEDED`; `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
