# Closing report - 443-portable-regsites-plugins
Backlog item: portable-regsites-check-skips-plugins - The portable registry-site check does not scan the plug-ins
Outcome: closed

## What changed

- `tools/check_portable_regsites.py` (run by every `build.cmd`): scans `src/*.{c,cpp,h}`,
  `src/common/**` without `dep/`, `src/reglib/src/*.{cpp,h}` and every `.c/.cpp/.h` under
  `src/plugins` (enabled and disabled plug-ins), extensions case-insensitive; a site is every code
  use of `HKEY_CURRENT_USER`, `HKEY_CURRENT_USER_LOCAL_SETTINGS` or `RegOpenCurrentUser` (comments and
  literals stripped, C++14 digit separators understood, lines split on `\n` only); a site is
  classified only by a comment that starts with `portable:`; a missing scan folder fails;
  `--root <dir>` (exit 2 on bad usage).
- New `tools/test_check_portable_regsites.py` (25 unittest cases, fixture trees in `%TEMP%`,
  `NEG_CHECK=<script>` runs them against another version of the check).
- 18 sites classified: 12 in plug-ins (mdview theme read; PictView *Set as Wallpaper* and the
  Registry Editor's *Open Folder > Active Folder* - "Windows setting changed on the user's request
  ..., PRIVACY.md"; the Registry Editor's root table and HKCR-half delete - the user's own edits; six
  Registry Editor reads; ZIP self-extractor root names) and 6 in `src/shexreg.c`.
- Registry Editor plug-in (found on the way, severity 3-4, pre-existing): `OpenActiveFolder` writes
  `LastKey` only from a path it read (`GetCurrentPathW` into a full-key buffer) through a key it
  created; the stored `RecentFullPath` gets a terminator; the FS constructor and `ChangePath` refuse a
  key that does not fit `CurrentKeyName` (IDS_LONGNAME) instead of copying past the end.
- `build.cmd` comment and `architecture/12-project-reference.md` name what is scanned and what is not.

## Measurements (before / after, commands)

- Before (main f257310a): a temporary unmarked `RegCreateKeyExW(HKEY_CURRENT_USER, ..., KEY_WRITE, ...)`
  in `src/plugins/zz_measure444/probe.cpp` and `src/common/zz_measure444.h` ->
  `python tools/check_portable_regsites.py` printed `OK (33 classified sites)`, exit 0.
- After: the tree `OK (51 classified sites)` (33 + 12 + 6), 1.1 s; the same kind of site in
  `src/plugins/regedt/zz_measure443.cpp` -> `build.cmd` stops with
  `Portable registry-site check FAILED` naming the line, exit 1 (file removed).
- Tests: `python -m unittest tools/test_check_portable_regsites.py` -> 25 tests OK; against main's check
  `FAILED (failures=17, skipped=2)`; mutants (splitlines, digit separator, any-identifier separator,
  mid-comment marker) each caught by their own test.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- `build.cmd` (Debug x64) -> `BUILD SUCCEEDED`; mdview / pictview / regedt / zip `.spl` rebuilt.
- saltests -> `saltests: 287804 checks, 0 failed` (after the `src/shexreg.c` markers; no core code
  changed afterwards).
- GUI probes: none (a static check). The Registry Editor fixes are NOT DRIVEN: the failure of a key
  create needs a denied ACL on the user's registry; a 512-character key path needs a real keyboard
  (the `-l` command-line path holds 520 characters) - release-checklist lines.

## Reviews (findings and what was done)

Five refute-first reviews, MUST 0 in every one (a relaunch of round 4 for a reviewer thought stopped
was stopped when the first reported):
1. SHOULD core `.c` / `src/common` subfolders not scanned (fixed, 6 shexreg.c markers); NOTEs missing
   folder, LOCAL_SETTINGS, marker in a string (fixed).
2. SHOULD extensions case-sensitive (fixed); SHOULD `OpenActiveFolder` uninitialised path (fixed);
   NOTE reglib headers (fixed); NOTE indirect writes (out of scope, recorded).
3. SHOULD checklist line owed (done at closing); NOTEs digit separator, mid-comment marker (fixed),
   regedt `RecentFullPath` / constructor overflow (fixed).
4. SHOULD test gap for `L'"'` (test added); SHOULD `ChangePath` overflow (fixed); NOTEs recorded.
5. NOTE stale GetLastError text in the new refusal (fixed); NOTE checklist route (wording).

## Owed to a person (the lines added to the release checklist)

Two lines in `manual-checks-owed-before-the-next-release` (feature 443): *Open Folder > Active
Folder* opens regedit at the key (non-ASCII too, root = top); a `reg:`-relative path making a key of
512+ characters is refused with "name too long" and a 511-character key still opens.

The CHANGELOG has no `## [Unreleased]` section (versions are the maintainer's); the entry for the next
release, to be added by the maintainer:

- **Registry Editor: a very long key path could overrun a buffer, and *Open Folder > Active Folder*
  could hand regedit a garbage key** (feature 443). Opening a key whose full path is 512 characters or
  longer (reachable only by a relative path typed below an already very deep key) is now refused with
  "name too long" instead of being copied past the end of the plug-in's buffer; *Open Folder > Active
  Folder* sends regedit the current key only when it was read whole, also for keys longer than 260
  characters, and writes nothing when regedit's settings key cannot be opened. For maintainers: the
  build's portable registry-site check (feature 428) now also reads every plug-in, the shared headers
  and the core's C files, so a plug-in that writes the user's registry directly fails the build.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- (3) `OpenActiveFolder`: unchecked `RegCreateKeyEx` handle; uninitialised path on a long key.
- (3) regedt `RecentFullPath` loaded without a terminator; FS constructor copied a key of up to ~532
  characters into `CurrentKeyName[512]`.
- (4) regedt `ChangePath` copied such a key from a typed relative path.
- (1) the new refusal's message carried a stale system error text.

## New Inbox items (slug - title)

None.
