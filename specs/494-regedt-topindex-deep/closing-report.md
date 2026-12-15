# Closing report - 494-regedt-topindex-deep
Backlog item: registry-editor-overflows-its-top-index-cache-below-deep-key - Registry Editor overflows its top-index cache below a key deeper than 259 chars
Outcome: closed

## What changed

- `src/common/saltopindexmem.h` (new): the top-index cache as a header-only template
  `CSalTopIndexMemW<PathCap, Levels>`; `Push` measures the path first and clears the cache instead of
  copying a path that does not fit (never cut, nothing written past the object); the decisions of the
  old `CTopIndexMem` unchanged.
- `src/plugins/regedt/regedt.h`: `CTopIndexMem` = `CSalTopIndexMemW<MAX_FULL_KEYNAME, 50>` (545
  characters; the panel's key path is at most 511) with a compile-time assert against the panel limit;
  `precomp.h` includes the header; the old bodies removed from `fs.cpp`.
- `fs3.cpp` (CMD_SEARCH), `fs5.cpp` (OpenFindDialog), `menu.cpp` (MID_FIND, MID_EXPORT): the path query
  gets the room left after `reg:` (`MAX_FULL_KEYNAME - len`).
- `finddlg2.cpp` (CMD_FINDFOCUS): the key opened to test that a found item exists is closed.
- `src/saltests/topindex494_tests.inc` (new) + `saltests.cpp`: `TestTopIndexMem494`.
- Probe `specs/494-regedt-topindex-deep/probe/topindex494_probe.ps1`.

## Measurements (before / after, commands)

- Before (main cc7e41fd, Debug x64): `tools\run_on_hidden_desktop.ps1 ... topindex494_probe.ps1 -Label before -Only DEEP`
  -> DEEP FAIL at the second Enter: "Debug Assertion Failed ... (L"Buffer is too small" && 0)"
  (`probe/result_before.txt`).
- After: the same probe, all rows -> SHORT PASS / PASS, DEEP PASS / PASS (down three levels of
  239 / 370 / 501 characters, up three, back at the base key, exit 0) - 4 PASS / 0 FAIL
  (`probe/result_after.txt`), registry restored identical.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> TOTAL: 0 finding(s).
- `.\build.cmd` -> BUILD SUCCEEDED (Debug x64).
- `saltests.exe` -> `saltests: 659414 checks, 0 failed`; negative controls: length check removed ->
  0xC0000409; `MAX_PATH` typedef -> `error C2338` (build fails).
- Probe `topindex494_probe.ps1` 4 / 0 (before: DEEP FAIL). No translations (no UI text changed).

## Reviews (findings and what was done)

- Review 1 (independent, refute-first): no MUST; re-ran the probe (4 / 0) and a negative control with
  the old `regedt.spl` (DEEP fails at down 2 as before). SHOULD 1 - nothing tied the plug-in's capacity
  to a test: fixed by `PathCapacity` + `static_assert` in `regedt.h` (negative control: build fails).
  SHOULD 2 - the boxes item should name the plug-in-only silent option: added to its *Notes*. NOTEs:
  *Findings fixed on the way* section added, the find-route bound corrected (index 538 of 545), call-stack
  lines of the old methods gone (accepted), locale comparison kept on purpose, changelog / checklist note
  at closing, scroll position proven by saltests only.

## Owed to a person (the lines added to the release checklist)

- No new check line: every probe row was driven on the hidden desktop. The checklist item's note on the
  443 deep-key check was updated (Enter down the chain is safe now; the boxes remain - Inbox).
- Add the CHANGELOG entry below: `CHANGELOG.md` has no `## [Unreleased]` section (versions are the
  maintainer's / `/tandem-release`'s).

### CHANGELOG entry (to add under the next release)

- **Enter below a very deep Registry Editor key could crash the program** (feature 494).
  - **Before:** in the Registry Editor, pressing Enter on a subkey while the panel showed a key whose
    full path was longer than 259 characters overwrote the plug-in's memory - the program could crash
    or misbehave later.
  - **Now:** the Registry Editor remembers the scroll position of every level for any key path the
    panel can show, and never writes past its memory. Below such a deep key a few "too long path name"
    messages are still shown on each step (a separate, known limit).

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- `menu.cpp` MID_EXPORT passed the whole buffer size at `path + len` like the find routes (severity 2,
  not reachable as an overflow) - now the room left.

## New Inbox items (slug - title)

- `registry-editor-shows-up-to-five-too-long-boxes-on-each` - Registry Editor shows up to five
  too-long boxes on each Enter below a 259-byte key
