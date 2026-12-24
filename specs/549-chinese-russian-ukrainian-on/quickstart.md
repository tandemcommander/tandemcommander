# Quickstart

1. `build.cmd full` - 22 modules x 11 languages.
2. `python probe/layout549.py <build tree> [languages]` - dialogs measured; 0 new findings against the shipped languages.
3. `python probe/coverage549.py` - 0 English texts without a reason, 0 stale pins, 0 repeated access keys.
4. `probe/ui549.ps1` (hidden desktop) for each language and theme; `probe/sbx549.ps1` (Windows Sandbox) under 1250 and 1252.
5. `saltests` - the plural table of `contracts/plural-rule.md`.
6. `build.cmd full release`; the language chooser lists eleven languages and English.
