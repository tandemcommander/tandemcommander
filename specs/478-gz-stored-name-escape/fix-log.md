# Fix log - 478 gz stored name escape

Backlog item `tar-a-gz-stored-name-with-dotdot-is-extracted-outside-target` (severity 8, area archives,
source analysis:2026_12_13). Maintainer decisions: none.

## Measurement before (main at 89cbd960)

- `.\build.cmd` (Debug x64) -> BUILD SUCCEEDED (no change, build current).
- New probe `probe/name478_probe.ps1` (fixtures `probe/mkname478.py`: a .gz with a hand-written
  RFC 1952 header - Python's gzip module writes only `os.path.basename` - a ustar tar by `tarfile`, a
  newc cpio by hand). Each row unpacks into `<row>\a\b\tgt`; any file under `<row>` outside `src` and
  `tgt` is an escape; NTFS streams of extracted files are listed (`Get-Item -Stream *`).
- Run on the hidden desktop: `probe/result_before.txt` - **10 RUN rows FAIL**, 2 PASS:
  - GZ-BS-UNP / GZ-MIX-UNP / GZ-BS-COPY: stored `..\..\esc478.txt` (and `up/..\..\esc478.txt`) ->
    `ESCAPED a/esc478.txt` (two levels above the target), no box - Unpack (Alt+F9, mask `*.*`) and
    F5 of the listed member alike. The item's note on `AgreeMask("*.*")` matching across a separator
    is thereby confirmed by measurement.
  - GZ-DEV-UNP: stored `Con.txt.` -> file `Con.txt.` (trailing dot kept).
  - GZ-DOTDOT-UNP / GZ-EMPTY-UNP: stored `..` / `dir/` -> "This name has already been used for a
    directory", nothing extracted.
  - TAR-NAMES-UNP / -COPY: `a.txt:hid` -> stream `a.txt:hid`; files `t.txt.`, `CON`, `nul.txt`;
    `q?.txt` and `d./x.txt` -> "(123) invalid name" box.
  - TAR-LINK-UNP: member `c:x.txt` + link `b.txt -> c:x.txt` -> file `c` with stream `x.txt`.
  - CPIO-NAMES-UNP: stream `a.txt:hid`, file `t.txt.`.
  - Controls PASS: GZ-PLAIN-UNP (`plain478.txt`), GZ-NONAME-UNP (archive's own name `data478.bin`).

## Callers enumerated

- `CDecompressFile::SetOldName` (fileio.cpp): one caller, `gzip/gunzip.cpp` (ORIG_NAME). `GetOldName`:
  only `CArchive::GetStreamHeader` (untar.cpp), which feeds `ListStream` and `UnpackStream` (Unpack,
  F5, F3 through the core) - all read the cleaned name.
- `SalTarNormalizeNameU8`: two calls in `CArchive::ReadArchiveHeader` (member name, link name) - the
  single point every tar / cpio / rpm / deb member name enters; listing, `IsNamePresent`,
  `UnpackOneFile`, the link resolver (309 / 325) and `WriteOutData` all read `header.Name` /
  `header.LinkName` after it. Plus saltests (reference checks of 309 / 396, unchanged).
- `salarcname.h` users (7zip, uniso, salsusp.h, saltests): only new functions were added.

## Implementation

- `src/common/salarcname.h`: `SalArcCleanPathComponentsU8` (N4, per-component one-name rule on a
  normalized path; separators and the trailing folder mark kept) and `SalArcStoredFileNameU8` (N5,
  last component + `SalArcCleanItemName`; false for empty / `.` / `..`).
- `src/plugins/tar/fileio.cpp` `SetOldName`: after `ConvertNameToU8` (UTF-8: `\` never inside a
  letter), buffer grown to len + 2, N5; false -> stored name dropped, `GetOldName` builds the
  archive's name. The feature-260 too-long flag is unchanged (a cut final part keeps the refusal).
- `src/plugins/tar/gzip/gunzip.cpp`: the `:`-only replacement ("FIXME") removed; the bytes are kept
  as stored, N5 cleans them.
- `src/plugins/tar/untar.cpp`: `CleanNormalizedName` (2 * len + 2 buffer, N4) after both
  `SalTarNormalizeNameU8` calls - before the empty-name rule (394 / 395), the folder mark, the length
  and depth bounds (306 / 321 / 393).
- `src/saltests/saltests.cpp` `TestArcNames478`: table of 18 paths, size / NULL cases, a property sweep
  over all 1,111,110 names of up to 6 characters of `a . space : \ / C O N ?` (normalized as the
  plug-in does: only safe components, separator count kept, idempotent, safe names byte for byte),
  17 stored-name cases. First build failed: a variable named `small` (a Windows header macro,
  `#define small char`) - renamed.

## Checks after

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- `.\build.cmd` -> BUILD SUCCEEDED; `saltests.exe` -> `saltests: 658213 checks, 0 failed`.
- Probe `probe/result_after.txt`: **24 PASS / 0 FAIL** (12 RUN + 12 END), registry restored and
  identical, no crash reports.

## Analyze findings (accepted)

- C1 MEDIUM: FR-003 names rpm / deb payloads; no probe row drives them - same `ReadArchiveHeader`
  site as tar / cpio (deb's data.tar and rpm's cpio payload are read by the same `CArchive`).
- C2 LOW: FR-007 (no UI text) - checked by the diff (no `.rc` / `.rh` change).
- U1 LOW: cleaning before the length bounds - placed right after normalization.

## Translations

None - no UI string, menu or dialog changed.

## Regression probes (after)

`probe/run_regress.ps1` (one hidden-desktop run per probe, results `probe/regress_*.txt`):
pax306 30 / 0, unp308 12 / 0, link309 16 / 0, cpio310 52 / 0, tar321 20 / 0, unp321 12 / 0,
link325 32 / 0, cpio393 28 / 0, dotdot396 12 / 0 (PASS / FAIL) - all as recorded by those features.

## Negative control

Both new functions short-circuited (N4 copies the path verbatim, N5 returns true without taking the
last component; `NEGATIVE CONTROL 478` lines, removed afterwards), full `build.cmd`:
- `saltests`: `658213 checks, 32 failed` (the table rows, the sweep, the stored-name cases);
- probe with that `tar.spl`: `probe/result_negctl.txt` - the same 10 RUN rows FAIL as at 89cbd960
  (escape `a/esc478.txt`, streams `a.txt:hid` / `c:x.txt`), controls PASS.
Header restored from the copy, rebuilt: BUILD SUCCEEDED, saltests 658213 / 0, probe again 24 / 0
(`probe/result_after.txt`, label `after-restored`).

## Review

### Review 1 (independent agent, refute-first) - no MUST

- Re-ran the probe at cc91f44b: 24 / 0; saltests 658213 / 0; callers enumerated independently (same
  list as above); data safety holds.
- **SHOULD-1 (severity ~3) - fixed.** A plain ustar name skipped the listing's length bound
  (`SalPaxNameUsableU8` ran only for PAX / GNU / cpio names: a ustar folder part fits by the field
  sizes). The cleaning's `_` before every device-name folder broke that: `aux/` x 62 + `f.txt`
  (prefix 155 + name 97 bytes) made the folder part > 255 bytes, the core's AddFile failed and the
  whole archive did not open ("Internal error: file data structure corrupted"); the same tar with
  `abc/` opened (reviewer's scratch probe, `%TEMP%\rev478`). Fix: `CleanNormalizedName` reports
  whether the name grew; such a name takes the bound like a PAX name (`untar.cpp`, the
  `nameGrew` condition) - the member is refused alone with feature 306's "(206)" box, the rest lists.
  New probe rows DEEP-AUX-UNP (extraction has no listing bound: both files), DEEP-AUX-COPY (one
  "(206)" box naming `_aux\_aux...\f.txt` at open, `ok.txt` copied), DEEP-ABC-COPY (control,
  unchanged name: both copied, no box). Before the fix (reviewer, at cc91f44b): DEEP-AUX-COPY FAIL.
- **NOTE-1 - fixed.** `SalArcCleanPathComponentsU8` restated the character / trailing-dot rule; it
  now copies the component and calls `SalArcNameDetail::CleanOneName` (no overwrite of the first
  letter: a prefix that does not fit is "out too small"). saltests unchanged and green (the sweep
  covers it).
- **NOTE-2 - fixed (severity 2, finding on the way).** `GetOldName`'s fallback (the archive's name
  without its extension) was not cleaned: an archive `..gz` gave `.` (the target folder itself,
  "already used for a directory" box). Now `SalArcCleanItemName` on the fallback (`..gz` -> `_`);
  ordinary names unchanged byte for byte. Probe row GZ-DOTARC-UNP.
- NOTE-3 (`LoadStr` vs `LoadStrU8` in the two out-of-memory branches) - each matches the code around
  it; not changed.

After the fixes: `build.cmd` BUILD SUCCEEDED (warnings C4267 in untar.cpp are the existing
`NameLen = strlen` lines, moved), saltests 658213 / 0, probe `probe/result_after.txt` **32 PASS / 0
FAIL** (16 RUN + 16 END).

Regression probes after review 1 (label regress478-review1): the same nine probes, the same counts, all 0 FAIL (`probe/regress_*.txt` overwritten).

### Review 2 (independent agent, refute-first) - no MUST, no SHOULD

- Re-ran at ae577a9c: build current, saltests 658213 / 0, encoding guard 0, probe 32 / 0 (its own
  hidden-desktop run), callers enumerated again (deb / rpm through `CArchive`, LZH / bzip2 / .Z store no
  name, the plug-in is read-only), the three review-1 fixes hold.
- NOTE-A (severity 1): the gunzip reader restarts its 64 KiB cap only at `/`, so a stored name over
  64 KiB whose short last part follows a `\` is refused as too long -> Inbox
  `gz-stored-name-over-64k-with-short-last-part-refused`.
- NOTE-B (severity 1): a hard link to `a:b` after members `a:b` and `a_b` (both cleaned to `a_b`) takes
  the latest one -> Inbox `tar-hard-link-to-name-clashing-after-cleaning-copies-other`.
- Both severity 1: by the maintainer's rule for a round with only severity 1-3 findings (2026-12-06 /
  2026-12-08, overrides "<= 5 fixed inside"), recorded in the Inbox and the run closes.
