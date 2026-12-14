# Closing report - 478-gz-stored-name-escape
Backlog item: tar-a-gz-stored-name-with-dotdot-is-extracted-outside-target - TAR: a .gz stored name with .. is extracted outside the target folder
Outcome: closed

## What changed

- `src/common/salarcname.h`: `SalArcCleanPathComponentsU8` (every component of a normalized path made
  safe by the one-name rule `SalArcNameDetail::CleanOneName`; separators and the folder mark kept) and
  `SalArcStoredFileNameU8` (the last component of a stored file name, made safe; "no usable name" for
  empty / `.` / `..`).
- `src/plugins/tar/fileio.cpp`: `SetOldName` keeps only the stored gzip name's safe last component
  (after decoding) or drops it for the archive's own name; `GetOldName`'s fallback (the archive's name)
  is made safe as well.
- `src/plugins/tar/gzip/gunzip.cpp`: the `:`-only replacement ("FIXME") removed - the rule covers it.
- `src/plugins/tar/untar.cpp`: member names and normalized link names cleaned right after the `..`
  normalization (`CleanNormalizedName`); a name the cleaning made longer takes the listing bound of
  feature 306 (review 1).
- `src/saltests/saltests.cpp`: `TestArcNames478`.
- No UI string, dialog, translation, plug-in interface or public claim changed.

## Measurements (before / after, commands)

- Before (main 89cbd960, `probe/result_before.txt`): `name478_probe.ps1` on the hidden desktop - 10 of
  12 RUN rows FAIL: a .gz storing `..\..\esc478.txt` wrote `<row>\a\esc478.txt` two levels above the
  target (Unpack and F5); tar / cpio `a.txt:hid` wrote an NTFS stream, `t.txt.` / `CON` / `nul.txt`
  kept, `q?.txt` / `d./x.txt` "(123)"; stored `..` / `dir/` could not be unpacked.
- After (`probe/result_after.txt`, label after-review1): 16 of 16 RUN rows PASS (32 / 0 with END rows),
  nothing outside the target, no stream, no box except the expected "(206)" of DEEP-AUX-COPY.
- Negative control (both rules short-circuited, `probe/result_negctl.txt`): the same 10 rows FAIL;
  saltests 32 failed.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- `.\build.cmd` -> BUILD SUCCEEDED (Debug x64).
- `saltests.exe` -> `saltests: 658213 checks, 0 failed`.
- Regression probes (`probe/run_regress.ps1`, after review 1): pax306 30/0, unp308 12/0, link309 16/0,
  cpio310 52/0, tar321 20/0, unp321 12/0, link325 32/0, cpio393 28/0, dotdot396 12/0.

## Reviews (findings and what was done)

- Review 1: no MUST. SHOULD-1 (a ustar archive with device-name folders filling the fields failed to
  open after the cleaning) fixed with the `nameGrew` bound + 3 probe rows; NOTE-1 (the rule restated)
  fixed - calls `CleanOneName`; NOTE-2 (fallback name `..gz` -> `.`) fixed + probe row; NOTE-3 kept.
- Review 2: no MUST, no SHOULD; two severity-1 NOTEs to the Inbox (maintainer rule for rounds with only
  severity 1-3 findings).

## Owed to a person (the lines added to the release checklist)

- None for the release checklist (every row was driven on the hidden desktop).
- The CHANGELOG has no `## [Unreleased]` section (the tree is prepared for 0.6.0); the entry to add
  under the next version's heading:

  ```text
  - **Unpacking a .gz file could write its data outside the chosen folder** (feature 478).
    - **Before:** the TAR plug-in named the unpacked data of a .gz file by the "original name" stored in the file, chosen by whoever made it; a name such as `..\..\Startup\run.bat` was written two folders above the target, without a question (Unpack and Copy alike). Tar and cpio members with `:` in their name were written into a hidden NTFS stream of another file, and names ending in a dot or named `CON` created files other programs cannot open.
    - **Now:** only the last part of a stored name is used, made a safe Windows name; a stored name with no usable last part takes the archive's own name. Every folder and file name inside tar and cpio archives is made safe the same way (`a:b` becomes `a_b`, `t.txt.` becomes `t.txt_`, `CON` becomes `_CON`). Limits: two names that become the same meet the usual overwrite question; a stored name too long for Windows is still refused.
  ```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- The archive's own name used for a .gz without a usable stored name was not made safe (`..gz` gave
  `.`, the target folder itself) - fixed (review 1 NOTE-2), probe row GZ-DOTARC-UNP.
- A stored name of `..`, `.` or ending in a separator could not be unpacked ("already used for a
  directory") - now the archive's own name, probe rows GZ-DOTDOT-UNP / GZ-EMPTY-UNP.

## New Inbox items (slug - title)

- `gz-stored-name-over-64k-with-short-last-part-refused` - A .gz stored name over 64 KiB with a short last part after a backslash is refused
- `tar-hard-link-to-name-clashing-after-cleaning-copies-other` - TAR: a hard link to a name that clashes after cleaning copies the other member
