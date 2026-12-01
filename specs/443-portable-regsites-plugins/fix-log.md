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

## Analyze

One run: 0 CRITICAL, 0 HIGH. C1 (LOW, exit 2 not in the test list) fixed in tasks.md T003;
U1 (LOW, the failure path of OpenActiveFolder cannot be driven - creating a key under the user's
own HKCU does not fail without changing the user's registry permissions) accepted: code review.

## Implementation

- `tools/check_portable_regsites.py`: SCAN gets a recursive flag; `src/common` scans `.cpp` and
  `.h`; `src/plugins` recursive `.c/.cpp/.h`; token `\b(?:HKEY_CURRENT_USER|RegOpenCurrentUser)\b`;
  `--root <dir>` (exit 2 on bad usage); a scan folder that does not exist is skipped.
  Speed: the first version took ~4 s on a cold cache; a whole-file pre-filter (strip comments
  only in files that contain the token) brings it to 1.07 s (3 runs) - SC-005 (<= 2 s).
  Lines are split on "\n" only (`splitlines()` also splits on form feeds / Unicode separators
  and would report wrong line numbers).
- 12 markers: mdview/viewer.cpp (system read, OS theme); pictview/render2.cpp `SetAsWallpaper`
  and regedt/fs5.cpp `OpenActiveFolder` ("Windows setting changed on the user's request ...,
  PRIVACY.md"); regedt/fs.cpp root table and fs5.cpp `SafeDeleteHkcrHalf` ("the user's own
  registry edit"); fs5.cpp 6 reads (HKCR halves, key identity incl. `RegOpenCurrentUser`);
  zip/iosfxset.cpp (self-extractor target root name).
- Trap met: a Bash here-document collapsed the `\\` of `L"Software\\Classes"` in a session
  script (CLAUDE.md, 123) - its assert stopped it before any write; the edits were made with the
  editor.
- `build.cmd` comment and `architecture/12-project-reference.md` name the plug-ins.

## Measurement after

- `python tools/check_portable_regsites.py` before the markers: exit 1 listing exactly the 12
  plug-in sites (no false site); after: `OK (45 classified sites)` (33 + 12), exit 0.
- `python -m unittest tools/test_check_portable_regsites.py` -> `Ran 14 tests`, `OK`.
- Negative control 1: `NEG_CHECK=<git show f257310a:tools/check_portable_regsites.py>` ->
  `FAILED (failures=7, skipped=1)`: nested plug-in .cpp, plug-in .c, plug-in .h, src/common .h,
  RegOpenCurrentUser, marked count (3 vs 1), form-feed line; the core case passes (the harness
  runs the old script correctly).
- Negative control 2: the new check with `splitlines()` -> `test_line_number_after_form_feed`
  fails (1 failure).
- Build level: a temporary `src/plugins/regedt/zz_measure443.cpp` with an unmarked
  `RegCreateKeyExW(HKEY_CURRENT_USER, ...)` -> `build.cmd` prints
  `check_portable_regsites: FAILED ... src\plugins\regedt\zz_measure443.cpp:1: ...` and
  `Portable registry-site check FAILED`, exit 1 (file removed). (A new folder under src/plugins
  is stopped earlier by the plugins.cfg guard.)
- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- `build.cmd` -> `BUILD SUCCEEDED` (Debug x64); mdview / pictview / regedt / zip `.spl`
  rebuilt (16:49:52, after the edits). saltests not run: no core or `src/common` code changed.

## Findings fixed on the way

- (sev 3) regedt `OpenActiveFolder` ignored the result of `RegCreateKeyEx` and wrote `LastKey`
  through an uninitialised handle when it failed. Now `LastKey` is written only when the create
  returns ERROR_SUCCESS; regedit starts either way. NOT DRIVEN: the failure needs a denied ACL on
  the user's own `HKCU\...\Applets\Regedit` (would change the maintainer's registry); verified by
  reading the code and the build. The success path is unchanged (same calls, same order).

## Review

### Round 1 (independent agent, refute-first)

No MUST. Re-measured: 45 sites OK, 14/14 tests, NEG main 7 failures, an unmarked ftp site and a
removed mdview marker both reported in a scratch copy, all 32 token lines the check treats as
comment / literal are genuine.

- SHOULD-1 (sev 4): the core's `.c` files (`src/shexreg.c`, built into salamand.vcxproj) and
  `src/common` subfolders (`webhost/`) were not scanned, and the new architecture text claimed
  they were. Fixed: `src` scans `.c` too, `src/common` is recursive without `dep/`; 6 sites in
  `src/shexreg.c` marked: 345 / 349 the shell extension DLL's own unregistration (not compiled
  INSIDE_SALAMANDER), 356 / 360 / 608 not compiled (ENABLE_SH_MENU_EXT off), 539 not reached
  (TC_PORTABLE never registers the shell extension, salamdr1.cpp `#ifndef TC_PORTABLE`). Line
  105 holds the token but sits inside the commented-out block 53-268 - not a site (a marker added
  there first was removed). The doc now names the scanned folders and the separate programs that
  are not scanned (setup, salopen, shellext, translator, tserver - their own executables, not the
  portable program).
- NOTE-1: a missing scan folder was skipped silently. Now the check fails naming it.
- NOTE-2: `HKEY_CURRENT_USER_LOCAL_SETTINGS` (the user's registry) was ignored. Now counted (no
  code use in the scanned tree).
- NOTE-3 (pre-existing): `portable:` inside a string literal satisfied the check. Now the marker
  counts only inside a `//` or `/* */` comment (all 51 markers are comments).
- NOTE-4: FEATURE-HISTORY entry - done at closing.

After: check `OK (51 classified sites)` (33 + 12 + 6); tests `Ran 20 tests`, OK; NEG main
`FAILED (failures=12, skipped=2)`; NEG round-1 check `FAILED (failures=4, skipped=2)` (core .c,
common subfolder, LOCAL_SETTINGS, marker in a string); `build.cmd` BUILD SUCCEEDED; saltests
`287804 checks, 0 failed`; encoding guard TOTAL: 0.

### Round 2 (fresh independent agent, with round 1's findings)

No MUST. Re-measured in a scratch copy: main's check passes an unmarked pictview / 7zip site
(OK 33); HEAD reports both; 51 sites OK in 1.1 s; 20/20 tests; NEG main 12 failures, NEG
pre-review check 4 failures; all 6 shexreg.c markers verified true; no unscanned project
source of salamand.vcxproj or a plug-in project holds a site.

- SHOULD-1 (sev 3): extensions were matched case-sensitively (`src/plugins/zip/selfextr/RESOURCE.H`
  exists; a `NEWSITE.CPP` was skipped). Fixed: `name.lower().endswith(exts)`; test
  `test_upper_case_extension_fails`.
- SHOULD-2 (sev 3, pre-existing, same block as the fix on the way): `OpenActiveFolder` ignored
  the result of `GetCurrentPath`, which fails for a key path over MAX_PATH as UTF-8 and leaves
  its buffer uninitialised - then the garbage was written to regedit's `LastKey`. Fixed: the
  path is read with `GetCurrentPathW` into a `MAX_FULL_KEYNAME` buffer (holds every current key,
  no UTF-8 round trip), and `LastKey` is written only when both the read and `RegCreateKeyEx`
  succeed; regedit starts either way. NOT DRIVEN by a probe (it starts regedit.exe and writes the
  user's real `LastKey`): a release-checklist line is owed (a long key opens in regedit).
- NOTE-1 (sev 2, from 428): reglib headers were not scanned (`regparse.h` is compiled into the
  core). Fixed: reglib scans `.cpp` and `.h`; test `test_unmarked_reglib_header_fails`.
- NOTE-2: indirect writes (`SHRegSetUSValue`, HKCR's user half, `SystemParametersInfo`) are out
  of the item's scope ("direct" writes); the registry snapshot probe of 428 stays the runtime
  proof. No plug-in uses `SHReg*` / `SHSetValue` today. Recorded, no change.

After: check `OK (51 classified sites)`; tests `Ran 22 tests`, OK; NEG round-2 check
`FAILED (failures=2, skipped=2)` (upper-case extension, reglib header); NEG main
`FAILED (failures=14, skipped=2)`; `build.cmd` BUILD SUCCEEDED (regedt.spl 17:02:34); encoding
guard TOTAL: 0.

### Round 3 (fresh independent agent, with rounds 1-2)

No MUST. Re-measured: an unmarked ftp .cpp and src/common .h site -> HEAD exit 1 listing both,
main `OK (33)`; tree 51 sites in 1.1 s; 22/22 tests; NEG main 14 failures, NEG round-1 check 2.
`OpenActiveFolder` rewrite verified: same LastKey text for keys that fitted (leading `\` dropped,
root + key; empty at the root), no UTF-8 round trip, longest path 533 < MAX_FULL_KEYNAME 545.

- SHOULD-1: the owed release-checklist line was not yet written - done at closing (step 8.3).
- NOTE-1 (sev 2): an apostrophe of a C++14 digit separator (`1'000`) opened a "character
  literal" to the end of the line and hid a site on that line. Fixed: `is_digit_separator` (the
  run of identifier characters before the apostrophe starts with a digit: `1'000`, `0xFF'FF`;
  `L'a'` / `u8'a'` stay literals); test `test_digit_separator_does_not_hide_a_site`.
- NOTE-2 (sev 2): any `portable:` inside a comment classified a site (`// not portable: TODO`).
  Fixed: the comment must start with `portable:`; all 55 markers in the tree have that form;
  test `test_marker_in_the_middle_of_a_comment_does_not_count`.
- NOTE-3 (sev 3, pre-existing, met on the way): regedt loads `RecentFullPath`
  (WCHAR[MAX_FULL_KEYNAME]) from its configuration as up to MAX_FULL_KEYNAME*2 bytes with no
  terminator, and the FS constructor `wcscpy`s its key part (up to ~532 characters) into
  `CurrentKeyName[MAX_KEYNAME]`. Reachable only with a crafted value in the program's own
  configuration (the program saves `wcslen*2+2` bytes of a valid path). Fixed:
  `RecentFullPath[MAX_FULL_KEYNAME - 1] = 0` after the load (regedt.cpp), and the constructor
  takes the stored path only when its key fits (`wcslen(keyName) < MAX_KEYNAME`), else starts at
  the root (fs2.cpp) - refused, never cut. NOT DRIVEN (a crafted registry value plus a GUI run);
  verified by reading the code and the build; the next review covers it.
- NOTE-4: separate programs (tserver, translator, setup) not scanned - documented, no change.

After: check `OK (51 classified sites)`; tests `Ran 24 tests`, OK; NEG round-3 check
`FAILED (failures=2, skipped=2)` (digit separator, mid-comment marker); NEG main
`FAILED (failures=16, skipped=2)`; `build.cmd` BUILD SUCCEEDED (regedt.spl 17:07:23); encoding
guard TOTAL: 0.

### Round 4 (fresh independent agent; it ran 96 min - a relaunch at 18:40 for a reviewer thought
stopped was itself stopped when the first one reported)

No MUST. Re-measured: main's check passes an unmarked pictview site, HEAD reports it; 51 sites;
24/24 tests; the digit-separator and marker-start rules each caught by their own mutant; HEAD~1
and HEAD checkers strip every scanned line identically (no digit separators in the tree);
~30 character-literal cases keep the site; the regedt RecentFullPath / constructor change keeps
every valid stored path (terminator index <= 544, key <= 511) and the root fallback loses no
user data.

- SHOULD-1 (sev 2): a mutant `is_digit_separator` returning `j < i` (any identifier run) passed
  all tests. Fixed: `test_prefixed_character_literal_is_a_literal` (`L'"'; f(HKEY_CURRENT_USER); // "`
  must be reported). Mutant now `FAILED (failures=1)`.
- SHOULD-2 (sev 4, pre-existing, the same overflow as round 3's NOTE-3): `ChangePath`
  (regedt/fs2.cpp) `wcscpy`d the key of a typed path (limited only to MAX_FULL_KEYNAME, up to
  ~532 characters) into `CurrentKeyName[MAX_KEYNAME]` after a successful `RegOpenKeyExW` -
  writing up to ~21 WCHARs into `TopIndexMem`. Fixed: a key of MAX_KEYNAME characters or more is
  refused with IDS_LONGNAME (ChangePath returns FALSE, as its other refusals) - never cut, never
  copied past the end. The only other copy (the FS constructor) was bounded in round 3. NOT
  DRIVEN: the command-line panel path (`-l`, 2*MAX_PATH = 520) cannot hold the shortest prefix
  plus a 512-character key, so only a typed path reaches it (real keyboard) - a release-checklist
  line is owed.
- NOTE-1: `/// portable:` and `//! portable:` are rejected (fail closed) - now said in the
  docstring.
- NOTE-2: 55 markers vs 51 sites - 4 markers sit on lines that are not sites (comment-only
  lines / continuation); harmless.

After: check `OK (51 classified sites)`; tests `Ran 25 tests`, OK; NEG mutant
`FAILED (failures=1, skipped=2)`; NEG main `FAILED (failures=17, skipped=2)`; `build.cmd` BUILD
SUCCEEDED (regedt.spl 18:44:39); encoding guard TOTAL: 0.

### Round 5 (fresh independent agent, with rounds 1-4)

No MUST, no SHOULD. Re-measured: main's check passes an unmarked site added to
`pictview/render2.cpp` (OK 33), HEAD names `render2.cpp:733`; 51 sites; 25/25 tests; NEG main
17 failures; round 4's mutant caught. The `ChangePath` refusal: keys that fit unchanged, the
key handle closed, `CurrentKeyName` / `CurrentKeyRoot` / `RecentFullPath` untouched, the core
goes back to the old path or the rescue path (as for a missing key); modes 1-2 and the
`PathError` branch cannot reach it.

- NOTE-1 (sev 1): `Error(IDS_LONGNAME)` appended a stale `GetLastError()` text. Fixed:
  `SetLastError(ERROR_SUCCESS)` first, as the two refusals above it in fs2.cpp. Build
  SUCCEEDED (regedt.spl 18:49:52); one-line mirror of existing code - no further review round.
- NOTE-2: "only a typed path reaches it" was imprecise: absolute typed paths are capped at 260
  bytes by the core, so only a `reg:`-relative path appended to a current key of ~256+
  characters reaches a 512-character key. The release-checklist line describes that route.

## Owed to a person

Two lines added to `manual-checks-owed-before-the-next-release` (feature 443): Open Folder >
Active Folder opens regedit at the key (non-ASCII too); a `reg:`-relative path to a key of 512+
characters is refused with "name too long", 511 still opens.
