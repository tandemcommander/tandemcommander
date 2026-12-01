# Research - 443-portable-regsites-plugins

## R1 - Which uses are sites

- Decision: every use of `HKEY_CURRENT_USER` in code (comments and literals stripped) and every
  `RegOpenCurrentUser`, as the core's rule.
- Rationale: writes go through handles opened earlier (`SetAsWallpaper` opens with
  `KEY_SET_VALUE`, writes via `WpRegWrite(key, ...)`; regedt writes through `PredefinedHKeys`),
  so a textual write-only rule misses real writes. One rule for core and plug-ins.
- Alternatives: classify only lines with write APIs / write access masks - rejected (misses the
  handle and table cases above; the item's own two examples would partly escape).

## R2 - Which files

- Decision: `src/plugins/**/*.{c,cpp,h}` recursive; `src/common/*.{cpp,h}` (not `dep/`).
- Rationale: these are compiled into shipped modules; `.cs` (SpriteSheetPacker resource tool) and
  scripts are not. Off plug-ins are scanned too: enabling one is a `plugins.cfg` line.
- Measured: no HKCU use in code under `src/common/*.h`; `src/common/dep/wil/registry.h` has some
  (vendored, excluded).

## R3 - Testing the tool

- Decision: `--root <dir>` (default: the repository) and a `unittest` file building fixture trees
  under a temporary folder; negative control = the same test against the check of f257310a
  (`git show f257310a:tools/check_portable_regsites.py`), which has no `--root` - the control
  copies the old script into the fixture's `tools/` so its root (two levels above the script) is
  the fixture.
- Alternatives: a fixture folder committed in the repository - rejected: it would hold unmarked
  sites that the real scan of `src/` could pick up if placed wrongly; temp trees are cleaner.

## R4 - OpenActiveFolder

- Decision: `if (RegCreateKeyEx(...) == ERROR_SUCCESS) { set value; close }`; regedit starts in
  either case.
- Rationale: smallest change; the old code wrote through an uninitialised `HKEY` on failure.
