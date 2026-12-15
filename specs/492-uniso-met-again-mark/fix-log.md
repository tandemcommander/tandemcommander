# Fix log - 492-uniso-met-again-mark

Backlog item `iso-plug-in-an-iso-9660-folder-met-again-is-listed-empty-and` - "ISO plug-in: an ISO 9660
folder met again is listed empty and the image deleted". Item decisions: none.

## Measurement at 7da5092f (main, before any change)

- `.\build.cmd` (Debug x64, incremental: up to date).
- 401's probe, rows IS-HLINK and IS-LOOP, hidden desktop:
  `powershell -File tools\run_on_hidden_desktop.ps1 -Log %TEMP%\tc-measure-iso\before.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\401-uniso-share-length\probe\iso401_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label before-main -Only IS-HLINK,IS-LOOP"`
  - IS-HLINK: files A/X.TXT, TOP.TXT - b/x.txt never extracted - no window, **image deleted**.
  - IS-LOOP: five files, A/L/L met again (listed empty), no window, **image deleted**.
  - The defect is present and reachable: Unpack (Alt+F9) of the whole image with "Delete archive after
    unpacking" -> `CPluginInterfaceForArchiver::UnpackWholeArchive` (`uniso.cpp`) -> the listing
    (`CISOImage::ListImage` -> `CISO9660::ListDirectory` -> `ListDirectoryRe`) -> a folder met again
    returns `ERR_OK`, `ListingLeftOut.Incomplete` stays false -> the unpack succeeds -> the core deletes
    the image.

## Consumers of the met-again path (enumerated)

`CISO9660::ListDirectoryRe` is called from three places (`grep -n "ListDirectoryRe(" iso9660.cpp`):

1. `ListDirectory`, the fit walk (`FitCheck` TRUE, its own `fitVisited`) - quiet.
2. `ListDirectory`, the listing walk (`FitCheck` FALSE, its own `visited`) - the one that must mark.
3. `CountUnder` (called by `PickDirName` while the listing walk decides a Rock Ridge folder name):
   `FitCheck` TRUE, shares the listing walk's `Visited`, its keys taken out afterwards (`VisitedLog`) - quiet.
4. Recursion inside `ListDirectoryRe` - inherits the walk's `FitCheck`.

The reader already marks with `if (!FitCheck) Image->ListingLeftOut.SetIncomplete();` elsewhere (a chain
out of memory, a chain not listed) - the same convention. `.` / `..` records are skipped before descent
(first identifier byte 0x00 / 0x01; Joliet identifier length 1), so a well-formed image never meets a
folder again.

## Change

- `src/common/salisowalk.h`: `SalIsoMetAgainMarks(bool quietWalk)` - a folder met again marks the
  listing only in a walk that is not quiet.
- `src/plugins/uniso/iso9660.cpp` `CISO9660::ListDirectoryRe`: on `!Visited->insert(key).second`,
  `if (SalIsoMetAgainMarks(FitCheck != FALSE)) Image->ListingLeftOut.SetIncomplete();` then `ERR_OK`
  as before (the folder listed empty, the walk goes on). Comments in `ListDirectory` updated.
- `src/saltests/saltests.cpp`: `TestIsoWalk492` - the rule, and a model of the listing walk with 328's
  count walks sharing its visited set (401's five images + a well-formed tree, with and without count
  walks; a count walk meeting a folder of the listing walk stays quiet; count walks leave no keys).
- `specs/492-uniso-met-again-mark/probe/iso492_probe.ps1`: 401's probe with IS-LOOP and IS-HLINK
  expecting the image kept (images by 401's `img401.py`).

## Probe

- Before (main's code, the build of 7da5092f): `probe/result_before.txt` - PASS 8 / FAIL 2 (IS-LOOP,
  IS-HLINK: image kept False, want True).
- After: `probe/result_after.txt` - PASS 10 / FAIL 0; IS-SHARE / IS-SHARE2 / IS-MANY delete the image with
  every file as before; IS-LOOP / IS-HLINK keep it, no window; registry restored and identical.

## Checks

- `.\build.cmd` -> BUILD SUCCEEDED (warnings C4267 in xdvdfs.cpp:119, iso9660.cpp:467, udf.cpp:859 are
  pre-existing - not lines of this change).
- saltests: 659,354 (main, 491's record) -> 659,373 checks, 0 failed (`TestIsoWalk492`, 19 checks; review 1
  added a case (659,377), review 2 removed it again - final 659,373 / 0).

## Regressions (the same build)

- 328 `iso328_probe.ps1` -> `probe/regress_328.txt`: PASS 20 / FAIL 0 (LOOP-RR / LOOP-J answer; G / X /
  L / J rows of well-formed images unchanged).
- 400 `iso400_probe.ps1` -> `probe/regress_400.txt`: PASS 48 / FAIL 0.
- 368 `iso368_probe.ps1` -> `probe/regress_iso368.txt`: PASS 24 / FAIL 0 / NOT DRIVEN 1 (G-BIG: its 4 GiB
  seed `big.iso` is made only by `mkimg368.sh` in WSL and is absent here - a multi-extent file row, not
  the folder walk; 368's own record ran it).
- 403 `iso403_probe.ps1` -> `probe/regress_iso403.txt`: PASS 16 / FAIL 0.
- 326 `iso326_probe.ps1` -> `probe/regress_iso326.txt`: PASS 28 / FAIL 0.
- 327 `iso327_probe.ps1` -> `probe/regress_iso327.txt`: PASS 77 / FAIL 0.

## Negative controls (T007)

- The probe's own negative control is the before run: main's code (the rule absent = "never marks")
  fails IS-LOOP and IS-HLINK (8 / 2).
- Mutant A of `SalIsoMetAgainMarks` (`return true;` - quiet walks mark too): saltests 659,373 checks,
  **3 failed** (the rule; the fit walk alone on IS-HLINK and IS-LOOP).
- Mutant B (`return false;` - never marks): saltests **7 failed** (the rule; IS-HLINK / IS-LOOP with
  and without count walks; the hard link met by the listing walk after a count walk; the loop).
- Header restored from a copy (`git diff` shows only the feature's 14 lines), rebuilt: BUILD SUCCEEDED,
  saltests 659,373 / 0, `uniso.spl` newer than the header.
- Note: in a well-formed image a count walk never meets a folder again (its keys leave the set after
  it, `.` / `..` are skipped), so mutant A is expected to pass the probes (reasoned, not run); the quiet rule matters only for crafted
  images and is held by saltests (the item's *Notes*: "a count walk must stay quiet").

## Encoding guard

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.

## Translations

- None: no UI string, menu or dialog changed (no `.rc` / `.rh` touched).

## Review

### Review 1 (refute-first, independent agent) - no MUST

- Re-ran: build, saltests 659,373 / 0; the probe 10 / 0; its own negative control (main's `iso9660.cpp`
  in a scratch worktree, `uniso.spl` swapped into a copy of the build tree) 8 / 2 (IS-LOOP, IS-HLINK
  image kept False); mutant A 3 failed; 328's probe 20 / 0. Callers enumerated (fit walk, listing walk,
  `CountUnder`; `ListImage` one `ListDirectory` per session; `ListingLeftOut` read only by the whole
  unpack); CL / RE never followed; no data-loss path (fail closed only).
- SHOULD 1 (severity 2, in scope - fixed): 401's probe now fails IS-LOOP / IS-HLINK by design and only
  quickstart said so - a note in `specs/401-uniso-share-length/probe/iso401_probe.ps1` .NOTES names
  `iso492_probe.ps1` as the regression probe for those rows; the FEATURE-HISTORY entry says it too.
- NOTE 1 (severity 2, in scope - fixed): no test showed a count walk staying quiet (under mutant A
  every count-walk check passed); two test comments were wrong (a "B" that the image does not have;
  "only count walks meet a folder again" in a tree where none is met again). Fixed: the model gained
  `LeftOut` (a folder the listing counts, then leaves out - 328's refused name); a new case where only
  the count walk of such a folder meets an ancestor again (not marked; the same tree listed: marked);
  comments corrected. Mutant A now fails **4** (the new `!w.Marked`, saltests.cpp in `TestIsoWalk492`),
  mutant B **8**; header restored, rebuilt, saltests 659,377 / 0; probe `probe/result_final.txt` 10 / 0.
- NOTE 2 (whole unpack fails silently, image kept, no window): FR-003 by design, as UDF / Xbox since
  400 - recorded, no change.
- NOTE 3 (Rock Ridge decide mode + hard-linked folder not driven through the product): covered by the
  saltests model only - recorded.

### Review 2 (refute-first, independent agent; focus on the changes since review 1) - no MUST

- Re-ran: saltests 659,377 / 0; the probe 10 / 0; `TestIsoWalk492` extracted into a harness: mutant A 4
  failed, mutant B 8 failed; encoding guard 0.
- SHOULD 1 (severity 3, in scope - fixed): the probe could not tell which walk marks - a product mutant
  `SalIsoMetAgainMarks(FitCheck == FALSE)` (only the quiet walks mark) passed it 10 / 0, because 401's
  images are plain ISO 9660 and the fit walk meets the same folder before the listing walk. Fixed: a
  Joliet image (`probe/img492.py jolhlink`: A and B at one block with one length; a Joliet volume has no
  fit walk and no count walks) and the probe row **JO-HLINK** (image kept). Measured:
  - the inverted mutant (built in the tree, `iso9660.cpp` restored from a copy afterwards):
    `probe/result_negctl_inverted.txt` PASS 11 / FAIL 1 - JO-HLINK image deleted;
  - main's `iso9660.cpp` (`git show main:...`, restored afterwards): `probe/result_before_jo.txt`
    JO-HLINK FAIL (image deleted) - the row's before;
  - the feature: `probe/result_final.txt` PASS 12 / FAIL 0.
- SHOULD 2 (severity 2, in scope - fixed): review 1's added saltests case (a folder counted, then left
  out by the listing) is unreachable in the plug-in - `CountUnder` walks a name only after the same
  `SalListingAcceptsDirU8` length rule `AddFileDir` applies, and a refused folder marks the listing
  anyway (`ListingLeftOut.Add`). Removed with its `LeftOut` model member; a comment now says the quiet
  rule changes nothing observable in the plug-in and is pinned by the rule's own checks (mutant A: 3
  failed, mutant B: 7 failed, as before review 1). Review 1's NOTE 1 text above overstated that case.
- NOTE 1: the FEATURE-HISTORY entry is written at closing - it names `iso492_probe.ps1` as the
  regression probe for 401's IS-LOOP / IS-HLINK rows.
- NOTE 2 (fixed): clang-format of `TestIsoWalk492` (comment alignment; `clang-format --lines`).
- Earlier notes unchanged: a folder met again that is empty also marks (fail closed, as UDF / Xbox);
  silent failure of the whole unpack (FR-003); Rock Ridge decide mode + hard link not driven through the
  product.
- After the fixes: BUILD SUCCEEDED, saltests 659,373 / 0, probe 12 / 0, `git diff` of
  `src/plugins/uniso/iso9660.cpp` against HEAD empty after both temporary builds.
