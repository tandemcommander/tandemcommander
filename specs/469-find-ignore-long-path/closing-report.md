# Closing report - 469-find-ignore-long-path
Backlog item: the-find-ignore-list-copies-a-path-longer-than-259-bytes - The Find ignore list copies a path longer than 259 bytes into a fixed buffer
Outcome: closed

## What changed

- `src/finddlg2.cpp` `CFindIgnoreDialog`: the list shows an ignore path through `SalElbDisplayCopyU8`
  (whole, or cut at a whole letter, display only) instead of `strcpy` into the edit list box's
  260-byte buffer; it reports a cut display (`Cut`). `CFindOptionsDialog`: the same helper.
- `src/edtlbwnd.h` / `src/edtlbwnd.cpp`: `EDTLB_DISPINFO::Cut` (appended, core-internal); the in-place
  edit of an item shown cut opens empty (Enter / Esc keep the item, a typed text replaces it whole).
- `src/find.cpp` `CFindIgnore::Load`: the stored path is read at its own size (`GetSize` + heap).
  `CFindIgnore::Prepare`: a heap buffer of the path's length, no 2*MAX_PATH refusal.
- `src/common/salelbtext.h` (new) + `src/saltests/elb469_tests.inc` (saltests).
- Probe `probe/find469_probe.ps1` (new).

## Measurements (before / after, commands)

`powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\469-find-ignore-long-path\probe\result_<label>.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\469-find-ignore-long-path\probe\find469_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label <label>"`

- before (main dfb64651): 5 PASS / 9 FAIL - Find log > Ignore of a 495-byte folder overwrote the list
  box (DeleteObject failure box at the exit, hang, not saved); a 496-byte stored path gave "Error
  Loading Configuration (234)" and was emptied and saved empty; a long stored path + `ign469` found 0
  (every subfolder ignored).
- after (55ce6138 and later): 23 PASS / 0 FAIL (rows log, load, edit-empty, edit-char, edit-replace,
  edit-new, search, options-rename); registry restored identical, fixture removed.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> TOTAL: 0 finding(s)
- `.\build.cmd` -> BUILD SUCCEEDED (no UI string changed: no `.slt` refresh, `build.cmd full` not needed)
- saltests -> 657874 checks, 0 failed
- probe 469 -> 23 / 0; probe 468 (`ft468_probe.ps1`, the other edit lists) -> 47 / 0

## Reviews (findings and what was done)

- Review 1: MUST - a changed text of the cut in-place edit was stored cut -> the edit refused (c4f98aaa);
  3 NOTE (import skip accepted, no cut mark accepted, line endings fixed).
- Review 2: SHOULD - refusing took away renaming a long Find options name -> the edit opens empty
  (55ce6138), keep-whole helper removed; NOTEs answered by the same change.
- Review 3: 0 MUST / 0 SHOULD; NOTE documents (updated), Load read failure (severity 1, Inbox), long
  invalid item (accepted), CHANGELOG (added). Negative control: guard removed -> 4 rows fail.

## Owed to a person (the lines added to the release checklist)

- `manual-checks-owed-before-the-next-release`: "Long Find ignore paths edited in place with a real mouse
  and keyboard (feature 469 ...)" - the Find log route with a real denied folder, a click on the
  selected row / the header's Modify / F2 opening the empty edit, the same in Find > Options > Manage.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- The loader's 260-byte read and `Prepare`'s 520-byte refusal (measured, rows load / search).
- Find options names of 260-529 bytes: a changed cut name was stored cut since 468 (row options-rename).

## New Inbox items (slug - title)

- find-ignore-item-becomes-empty-when-its-path-cannot-be-read - A Find ignore item becomes empty when its stored path cannot be read
