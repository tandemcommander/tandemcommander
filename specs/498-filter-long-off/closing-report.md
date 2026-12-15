# Closing report - 498-filter-long-off
Backlog item: filter-dialog-cannot-switch-off-a-panel-filter-longer-than - Filter dialog cannot switch off a panel filter longer than 259 bytes
Outcome: closed

## What changed

- `src/dialogs3.cpp` `CFilterDialog`: every limit of Change Filter is the panel's mask group
  (`MAX_GROUPMASK`, 1000 bytes + zero) instead of `MAX_PATH`: the byte check at OK
  (`DlgItemTextFitsU8`), the check group's `EditLine`, the read in `Transfer`, the combo's typing
  limit (1000 characters). The panel's current filter always fits, so "Do not use filter" and an
  unchanged long filter are never refused; a text over 1000 bytes is refused, never stored cut.
- `src/mainwnd2.cpp`: the panel's saved `Filter` value is read into `MAX_GROUPMASK` (was `MAX_PATH`:
  "Error Loading Configuration (234)" at start and the filter lost); the `ConfigVersion < 22`
  conversion is bounded.
- `src/common/saldirlinefilter.h` (new, header-only) + `src/fileswn1.cpp`: the directory line shows
  the whole filter (was cut at 259 bytes, possibly inside a UTF-8 character).
- `src/saltests/dirlinefilter498_tests.inc` (new): 8 checks of the header.
- `specs/270-mask-filter-label-fits/probe/mask270_probe.ps1`: the filter rows test the new limit
  (1001 bytes refused, 1000 accepted).
- No UI string, dialog or resource change; no `.slt` refresh needed.

## Measurements (before / after, commands)

Probe `probe/fltlong_probe.ps1` on the hidden desktop (`tools\run_on_hidden_desktop.ps1`), 392's
state (tab 1 with a 300-byte filter):

| Row | Before (a86506e6) | After |
|---|---|---|
| dontuse | FAIL (refused "too long") | PASS |
| unchanged | FAIL | PASS |
| edited (306 B, history whole) | FAIL | PASS |
| max-1000 | FAIL | PASS |
| over-1001 | PASS (control) | PASS |
| type-at-end | FAIL (259-unit limit) | PASS |
| restart | FAIL (box 234, filter lost) | PASS |
| utf8-1000 / utf8-1003 / restart-utf8 | (added later) | PASS |

Files: `probe/result_before.txt`, `probe/result_before_groups.txt`, `probe/result_after.txt`
(20 PASS / 0 FAIL with END rows).

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`
- `.\build.cmd` -> `BUILD SUCCEEDED`
- `saltests: 659642 checks, 0 failed` (negative control of the header: 3 failed)
- 498 probe 20 / 0; 392 probe 8 / 0 (`probe/regress_392.txt`); 270 filter rows 6 / 0 at the new
  limit (`probe/regress_270_flt.txt`)

## Reviews (findings and what was done)

- Review 1: no MUST. SHOULD 1 (no test for the directory line) -> header + saltests; SHOULD 2 (270's
  rows failing by design) -> moved to the new limit; NOTE 1 -> `restart-utf8` row; NOTES 2-4
  accepted (fix-log).
- Review 2: no MUST / SHOULD. NOTE 3 (270's header print) fixed; NOTE 1 accepted; NOTE 2 done here
  (FEATURE-HISTORY names 270's limit change).

## Owed to a person (the lines added to the release checklist)

- None to the release checklist (every row was driven on the hidden desktop).
- `CHANGELOG.md` has no `## [Unreleased]` section (0.6.0 was prepared on 2026-12-12): add the entry
  below when the next release section is opened.

CHANGELOG entry text:

```text
- **A panel filter longer than 259 bytes could not be switched off, kept or changed, and was lost at the next start** (feature 498).
  - **Before:** with a tab's filter longer than 259 bytes (a tab can hold 1000), Change Filter refused every OK with "The path specified is too long." - also with "Do not use filter" - and its field took no more typing; after a restart with such a filter active, the program showed "Error Loading Configuration: More data is available" and the panel came up without the filter. The directory line showed only the first 259 bytes of the filter.
  - **Now:** Change Filter accepts a filter up to 1000 bytes (the panel's capacity) and switches it off, keeps it or stores an edit whole; the filter is restored whole after a restart and shown whole in the directory line. Limits: a filter over 1000 bytes is refused (with letters outside ASCII the limit counts bytes, so fewer letters fit); the message still speaks of a path.
```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- Severity 3: the directory line cut the filter at 259 bytes, possibly inside a UTF-8 character -
  now whole (`saldirlinefilter.h`, 8 saltests checks).
- Severity 2: the `ConfigVersion < 22` conversion could `strcat` an old history entry of any length
  into the filter buffer - now used only when it fits (not driven).

## New Inbox items (slug - title)

None.
