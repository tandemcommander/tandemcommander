# Fix log - 481 ZIP member names with `..`

Backlog item `zip-a-member-named-with-dotdot-is-extracted-outside-target` (analysis 2026_12_13
TC-SEC-001, severity 8). Maintainer decisions: none.

## Measurement before (main at 1a968776)

- Built Debug x64 at HEAD (`.\build.cmd`, up to date).
- Fixture `probe/mkdotdot481.py make <dir>` (Python `zipfile`, names set verbatim after `ZipInfo`
  construction): `dotdot481.zip` = `../../escape1.txt`, `..\..\escape2.txt`, `x/../../../escape3.txt`,
  `sub/./a.txt`, `trail.`, `CON`, `con.txt`, `ok.txt`; plus `plain481.zip`, `del481.zip`,
  `twin481.zip`, `add481.zip`.
- Probe `probe/zip481_probe.ps1` on the hidden desktop (`tools\run_on_hidden_desktop.ps1`), result
  `probe/result_before.txt`:
  - **UNP-DOTDOT FAIL** (Alt+F9 into `<row>\a\b\tgt`): `WRITTEN OUTSIDE a/escape1.txt, a/escape2.txt,
    a/escape3.txt` - two levels above the target; then "Cannot create directory ...\tgt\sub\." (the
    `.` component), the probe answered Cancel, nothing else extracted.
  - **COPY-DOTDOT FAIL** (archive in the panel, Select All, Copy): the same three files outside.
  - UNP-PLAIN PASS (safe names).
  - DEL-CON PASS (deleting the member `CON` - shown as `CON`).
  - DEL-TWIN reported FAIL - **a probe defect**, not the product: the check read `$a[0]` of a single
    member that PowerShell returned as a string (`'a'`). The facts show the right result (one of the two
    members deleted). Fixed in the probe (`$a = @($a)`) before the after run.
  - **ADD-OVER FAIL** (expected before): a disk file `_CON` copied into {`CON`, `keep.txt`} was stored
    beside `CON` without a question.
- Reachability: Alt+F9 -> `CZipUnpack::UnpackWholeArchive` -> `MatchFilesToMask` (`ProcessName` of
  every member) -> `ExtractFiles` -> `ExtractSingleFile` joins `fileInfo->Name` to the target; the core
  canonicalizes `..` in `SafeFileCreate` / `CheckAndCreateDirectory`. Panel Copy -> `UnpackArchive` ->
  `MatchFiles` (same `ProcessName`) -> `ExtractFiles`. Default configuration, ZIP plug-in `on`.

## Consumers of `ProcessName` (fix protocol: enumerated by `grep -n ProcessName src/plugins/zip`)

| Site | Use | Buffer |
|---|---|---|
| list.cpp `ListArchive` | the panel listing | `fileInfo.Name` malloc(MAX_HEADER_SIZE) |
| extract.cpp `FindFile` | F3 / `UnpackOneFile`: panel name + index vs member | `tempName` |
| extract.cpp `MatchFilesToMask` | Alt+F9 / whole archive | `tempName` |
| common.cpp `MatchFiles` | panel extract, delete (name + index for files, name for folders) | `tempName` |
| del.cpp | files below the folder of a deleted selection (root count) | `tempName` |
| add.cpp (2x) | case-twin scan; overwrite matching of added files | `inZip` |

## Implementation

- `src/common/salzipname.h`: `SALZIP_CLEAN_NAME_SIZE`, `SalZipCleanMemberName` (step 1 = ProcessName's
  pass before 481, verbatim; step 2 = 087's `SalArcCleanItemPath`; folder mark returned; scratch behind
  the output, so no allocation and no failure path), `SalZipMemberPathIsSafe` (the join check; out of
  memory -> unsafe).
- `src/plugins/zip/common.cpp` `ProcessName`: after the UTF-8 conversion calls `SalZipCleanMemberName`;
  the folder mark sets `FILE_ATTRIBUTE_DIRECTORY` as before; an impossible -1 gives `_` (never an unsafe
  name). The pre-481 conversion cap (a legacy name growing past 64 KiB in UTF-8 is cut at a whole
  character) is unchanged - spec Assumption.
- `ZIP_NAME_BUFFER_SIZE` (`typecons.h`, 3 x 64 KiB) for all seven `ProcessName` output buffers
  (list.cpp, extract.cpp x2, common.cpp, del.cpp, add.cpp). Each buffer's other uses copy by length
  (`_tcsdup`, `malloc(len + 1)`, `memcpy(len + 1)`), none assumes `MAX_HEADER_SIZE`.
- `src/plugins/zip/extract.cpp` `ExtractSingleFile`: before the disk change / local header / join,
  `SalZipMemberPathIsSafe(fileInfo->Name + RootLen + (RootLen ? 1 : 0))`; refused -> `ProcessError(
  IDS_ERRFORMAT, 0, name, PE_NORETRY | DialogFlags, &SkipAllDataErr)`; Cancel -> `IDS_NODISPLAY`, else the
  progress advances by the member's size; `*success` stays FALSE (Test reports the archive not OK).
  No new UI string.
- saltests `src/saltests/zipname481_tests.inc` (`TestZipNames481`, 87 checks): crafted names, folder
  mark, forms handled before 481, UTF-8, NUL inside, bad arguments, buffer bound (16,383 `con/`
  components -> 81,914 bytes, kept whole; 65,535-byte names), the join check's true / false cases, and
  200,000 random names against a verbatim copy of the old pass: 58,808 unsafe under the old pass, all
  safe and idempotent now, folder mark identical, 141,192 names step 2 leaves alone are byte-identical
  to the old output, nothing cut, every output accepted by the join check.

## Checks

- `.\build.cmd` -> `BUILD SUCCEEDED`, no warning in the recompiled zip / saltests sources.
- `saltests.exe` -> `saltests: 658417 checks, 0 failed` (480: 658,330; +87).
- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- Probe after (`probe/result_after.txt`): **12 PASS / 0 FAIL**: UNP-DOTDOT and COPY-DOTDOT 8 of 8 files
  in tgt with their data (`escape1.txt`, `escape2.txt`, `x\escape3.txt`, `sub\a.txt`, `trail_`, `_CON`,
  `_con.txt`, `ok.txt`), nothing outside, no window; UNP-PLAIN unchanged; DEL-CON asks "delete file
  `_CON`" and leaves `keep.txt`; DEL-TWIN deletes only the focused `a_` (the member `a_`; `a.` stays);
  ADD-OVER asks "Confirm File Overwrite" and replaces `CON` by `_CON` = new.
- **Negative control** (`probe/result_negative_main_zip.txt`): `main`'s `zip.spl` built in a detached
  worktree (`git worktree add --detach %TEMP%\tc481work\negwt main`, msbuild of zip.vcxproj with its own
  `OPENSAL_BUILD_DIR`), swapped into the build tree for the run and restored (hash checked): 9 PASS /
  **3 FAIL** - UNP-DOTDOT and COPY-DOTDOT `WRITTEN OUTSIDE a/escape1.txt, a/escape2.txt,
  a/escape3.txt`, ADD-OVER `_CON` stored beside `CON`.
- **Mutant** (T009, `probe/result_mutant_joincheck_only.txt`): `main`'s sources + only the new
  `salzipname.h`, `typecons.h` and `extract.cpp` (old `ProcessName`, new join check): UNP-DOTDOT and
  COPY-DOTDOT stop at the first crafted member with "Incorrect data format." (Skip / Skip All / Cancel;
  the probe closes it = Cancel) and **nothing is written outside** - the join check holds alone. The
  worktree files were restored with `git checkout --` afterwards.
- Panel names (US2, T010): COPY-DOTDOT selects all items the panel shows and the result has exactly the
  cleaned names - the listing shows what unpacking creates.

## Identity walk-through (T011)

- `MatchFiles` (panel extract, delete): the panel's folder path (`ZipRoot`, built by the core from the
  listing = cleaned names) is compared with the cleaned `tempName` prefix; files match by name **and**
  `ItemNumber` (`BSearchName`), folders by name. Same cleaned names on both sides.
- del.cpp root count: cleaned names against the cleaned `zipRoot`.
- add.cpp: `SalZipMemberIs` / `SalZipMemberIsOrIsIn` compare the cleaned member name with the added
  name below the panel folder; several matching members -> one question each (110). ADD-OVER shows it.
- `FindFile` (F3, `UnpackOneFile`): the panel's cleaned name against the cleaned `tempName` at the
  item's index.
- Other readers of stored names: `ReadLocalHeader` (common.cpp) reads the local name only for its
  length / extra field; repair.cpp's name loop is inside a comment (not compiled). No other path of the
  shipped plug-in is built from a stored name. (Corrected after review 1: the self-extractor stub
  `src/plugins/zip/selfextr/extract.cpp` `GetName` also keeps `..`, and `CZipPack::CreateSFX` can wrap
  any opened ZIP - but the stub is not in `salamand.sln`, no `*.sfx` is built or shipped, and without
  one `CreateSFX` stops with `IDS_NOSFXINSTALLED`: code not built or shipped, noted here only, stop-rules
  rule 11.)

## Timing (SC-006, T012)

- `probe/timing481.cpp` (cl /O2): 1,000,000 names per run, median of 5: old pass 150.2 ns/name, new
  299.6 ns/name (+149 ns; +15 ms per 100,000 members).
- `probe/open481_timing.ps1` (hidden desktop, Debug build, 100,000-member 11.4 MB archive, Change
  Directory into it, 5 runs each): `main`'s zip.spl median **1,230 ms**; new **1,287 ms** and **1,276 ms**
  (two runs bracketing the old one) -> **+4%**, within 10%. The result files had the locale's
  thousands separator (a non-ASCII byte) - stripped, the script now formats with `F0`.

## Deviations

- None from *Expected*. The item says "made safe ... where the listing reads it": the one routine that
  feeds the listing (and every other operation) cleans it - spec Clarification 1.

## Review

### Review 1 (independent, refute-first) - no MUST, no SHOULD

The reviewer rebuilt `main`'s `zip.spl` itself (`%TEMP%\rev481\negbuild`): 9 PASS / 3 FAIL (the same
three rows), branch build 12 / 0, saltests 658,417 / 0, encoding guard 0; `git status` left clean, the
branch's `zip.spl` restored (hash checked). Callers enumerated independently; members removed by delete
/ replace are picked by position (`del.cpp`, `LocHeaderOffs`), so two names cleaning to one cannot take
each other along. NOTEs and what was done:

1. The fix-log's self-extractor line was wrong - corrected above (stub not built or shipped: note only).
2. **The negative control did not show the trailing-dot and `CON` rows on their own** (the old build
   stopped at `sub\.` before reaching them). Fixed (severity 2, test only): fixture `winnames481.zip`
   (`trail.`, `CON`, `con.txt`, `ok.txt`) and probe row **UNP-WINNAMES**. Branch build
   (`probe/result_after.txt`, re-run): **14 PASS / 0 FAIL**. `main`'s zip.spl
   (`probe/result_negative_main_zip_winnames.txt`): **FAIL** - `missing: _CON, _con.txt, trail_; extra:
   CON, con.txt, trail.` (the old plug-in creates the device-named and dot-ending files through `\\?\`).
3. DEL-TWIN accepts either member deleted: the panel shows both as `a_`, so the probe cannot tell which
   one had the focus; that the focused one is the one deleted rests on the code (match by name and
   `ItemNumber`, delete by `LocHeaderOffs`). Accepted, recorded.
4. A member `a/..` becomes a file `a`; beside a folder `a` (from `a/b`) the panel shows a file and a
   folder of one name - an in-target collision only (unpacking meets the overwrite / create-directory
   error inside the target, nothing outside). Same class as 087's "two entries, one clean name"; accepted.
5. CHANGELOG / FEATURE-HISTORY: written at closing (step 8).

### Review 2 (independent, refute-first) - no MUST, no SHOULD

Re-measured: build up to date, saltests 658,417 / 0, encoding guard 0, branch probe 14 / 0; `main`'s
zip.spl swapped in for UNP-DOTDOT, UNP-WINNAMES, ADD-OVER: all three FAIL (restored, hash checked, tree
clean). Own fuzz harness: 3,000,000 hostile names (dots, spaces, both separators, `:`, NUL, tab, DEL,
device letters, overlong `C0 AE`, superscript digits, U+2024, full-width dot), each output joined to a
root and normalized by `GetFullPathNameW`: 0 escapes, 0 changed by normalization, 0 refused by the join
check (raw names as its control: 62,296 escapes). Overlong UTF-8 cannot become `..` in the core
(`SalU8ToW` rejects it). Every write from a member name goes through `ExtractSingleFile`; F3's refusal
can only be cancelled (`PE_NOSKIP`). Review 1's NOTEs checked as done; DEL-TWIN identity measured with a
scratch row focusing the second twin (focus 1 -> `a_` deleted, focus 2 -> `a.` deleted: delete follows the
panel item).

NOTEs: N1 (severity 1, test only) - add that second-focus row to the probe: per the maintainer's rule for
a round with only severity 1-3 findings, recorded as Inbox item
`zip-probe-481-the-del-twin-row-passes-whichever-of-the-two` (source `review:481`), not fixed here.
N2 (two names cleaning to one, put back through add: one question per member, replaced only after Yes)
and N3 (the pre-481 conversion cap unchanged) confirm the spec; no action.
