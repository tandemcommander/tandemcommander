# Quickstart - validating 517

From the repository root.

1. Unit tests (fixtures: popups, nested popups, bundle removal, the check):
   `python -m unittest tools/test_translate_match.py -v` -> OK.
   Negative control: `NEG_TOOLS=<copy of tools/ from main> python -m unittest tools/test_translate_match.py` -> failures.
2. Committed data: `python specs/517-menu-popup-captions/probe/dupkeys.py .` -> `menus with one caption on every popup: 0`.
3. Check: `cd tools && python -m translate.menucheck --language <every folder>` -> 0 findings, exit 0
   (against `main`'s translations: 66 findings, exit 1).
4. Merge stability: `python -m translate.merge --module <m> --templates <dir> --formality prefer_more --dry-run`
   for salamand, filecomp, diskmap, ftp, zip -> 0 gaps; `git diff --stat translations` after a real run
   with 0 gaps -> no popup row changes.
5. Build: `.\build.cmd full` -> BUILD SUCCEEDED, the build log shows `menucheck: 0 finding(s)`.
6. Built modules: `powershell -File specs/517-menu-popup-captions/probe/export_built_slg.ps1 -OutRoot <dir>`,
   then `python -m translate.menucheck --translations <dir>` -> 0 findings (before: 48).
