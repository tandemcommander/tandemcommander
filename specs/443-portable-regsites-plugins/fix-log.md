# Fix log - 443-portable-regsites-plugins

Backlog item `portable-regsites-check-skips-plugins` - The portable registry-site check does not
scan the plug-ins (review:428, finding B7 of feature 428). No maintainer decisions.

## Measurement before (main f257310a)

- `python tools/check_portable_regsites.py` -> `check_portable_regsites: OK (33 classified sites)`,
  exit 0.
- Temporary `src/plugins/zz_measure444/probe.cpp` and `src/common/zz_measure444.h`, each with an
  unmarked `RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\X", 0, 0, 0, KEY_WRITE, 0, &k, 0);` ->
  still `OK (33 classified sites)`, exit 0. Defect reproduced; files removed, tree clean.
- Reachability: `build.cmd` runs the check on every build (`build.cmd`, "Feature 428: the portable
  edition keeps its configuration ..."); the SCAN list holds only `src` (.cpp/.h, not recursive),
  `src/common` (.cpp) and `src/reglib/src` (.cpp).
- Code sites under `src/plugins` today (grep of `\bHKEY_CURRENT_USER\b` / `RegOpenCurrentUser`,
  comments excluded): mdview/viewer.cpp (theme read), pictview/render2.cpp `SetAsWallpaper`,
  regedt/fs.cpp `PredefinedHKeys`, regedt/fs5.cpp (`GetHkcrHalves`, `HkcrMachineHalfCopied`,
  `SafeDeleteHkcrHalf`, `AddRegRootIds` x3 incl. `RegOpenCurrentUser`, `GetRegKeyIds`,
  `OpenActiveFolder`), zip/iosfxset.cpp `HKeys`. `src/common/*.h`: comments only.

## Decisions (spec Clarifications)

- Every direct use in code is a site (not only "writes"): writes go through handles opened
  earlier, a textual write detection would miss them. Same rule as the core.
- All `.c/.cpp/.h` under `src/plugins`, recursive, on and off plug-ins alike; `src/common/*.h`
  added (not `src/common/dep`).
- `RegOpenCurrentUser` counts as a site.

## Findings fixed on the way

- (sev 3) regedt `OpenActiveFolder` ignored the result of `RegCreateKeyEx` and wrote `LastKey`
  through an uninitialised handle when it failed.
