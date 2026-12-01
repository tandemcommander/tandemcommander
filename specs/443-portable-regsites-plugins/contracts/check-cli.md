# Contract - `tools/check_portable_regsites.py` command line

```text
python tools/check_portable_regsites.py [--root <dir>] [--help]
```

- No argument: scans the repository the script lives in.
- `--root <dir>`: scans `<dir>` instead (tests).
- `--help` / `-h` / `/?`: prints the module text, exit 0.
- Scanned: `src/*.{cpp,h}`, `src/common/*.{cpp,h}`, `src/reglib/src/*.cpp`,
  `src/plugins/**/*.{c,cpp,h}`. A scan folder that does not exist is skipped.
- Exit 0, last line `check_portable_regsites: OK (<n> classified sites)`.
- Exit 1, first line `check_portable_regsites: FAILED - ...`, then one line per unclassified site:
  `  <path relative to the root>:<line>: <stripped line text>`.
- Exit 2: an unknown argument or `--root` without a folder (usage on stderr).
