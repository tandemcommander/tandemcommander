# Fix log - 485-pictview-libexif-update

Backlog item `pictview-exif-library-is-libexif-0-6-20-without-later-fixes` (severity 7, area
pictview, source analysis:2026_12_13). No maintainer decisions on the item.

## 1. Measured at HEAD 26410254 (on `main`, before the feature)

### Which library the tree holds

Upstream cloned read-only to `%TEMP%\tc_libexif\upstream` (github.com/libexif/libexif). Every
vendored `src/plugins/pictview/exif/libexif/**/*.c|h` compared with `diff -w` (BOM and CR removed)
to the same file of each release tag:

| Tag | differing lines |
|---|---|
| libexif-0_6_18-release | 1,738 |
| libexif-0_6_19-release | 1,090 |
| **libexif-0_6_20-release** | **128** |
| libexif-0_6_21-release | 334 |

The 128 lines against 0.6.20: MSVC warning pragmas (`exif-content.c`, `exif-entry.c`,
`exif-loader.c`, `exif-tag.c`, the four maker-note data files); `i18n.h` `_()` -> `TranslateText`;
`exif-mem.c` `#include <crtdbg.h>`; the 132 IFD1 guard (`exif-data.c`); the 142 wide loader
(`exif-loader.c/.h`); `b` -> `b2` in two Nikon cases; upstream commits after 0.6.20 (Exif version
"0230", three Canon lenses, NULL description guards in `mnote-canon-tag.c` / `mnote-fuji-tag.c`,
the Olympus "internal inconsistency" check, doc comments). **None of the CVE fixes of 0.6.21
(2012) or later.**

### Reproduction (ASan harness)

`probe/exif_asan_harness.c` does what EXIF.DLL's `EnumExifData` does (every tag's
`exif_entry_get_value` into `char value[256]`, every MakerNote value into `char val[256]`, titles,
descriptions) through `exif_data_new_from_data`, the ExifLoader and the no-fixups load of
`get_exif_data_no_fixups`. Built with `probe/build_harness.ps1` (`cl /fsanitize=address /Od /MD`)
against the vendored sources. Inputs from `probe/make_cve_inputs.py` (each a bare Exif block and a
minimal JPEG):

| Input | HEAD |
|---|---|
| control_plain (.exif / .jpg) | ok |
| rational_overflow: PrimaryChromaticities, 60 RATIONAL components | **stack-buffer-overflow WRITE** in `strncat` <- `exif_entry_format_value` (exif-entry.c:562) <- `exif_entry_get_value` (:1364) |
| xp_unterminated: XPTitle, 8 bytes, no terminating 0 | **heap-buffer-overflow READ** in `exif_convert_utf16_to_utf8` (exif-utils.c:225) <- exif-entry.c:1359 |
| nikon_lens_div0: Nikon v2 maker note, tag 0x0084, denominators 0 | **int-divide-by-zero** in `mnote_olympus_entry_get_value` (mnote-olympus-entry.c:571) |

Mutation run (`harness fuzz seeds.txt 20000 1`, seeds = the 91 JPEGs of the public collection
`ianare/exif-samples` + the control file): **crash at iteration 1033** (Nikon divide by zero,
mnote-olympus-entry.c:573), 3 s.

### Reachability

PictView's *Exif information* (`CMD_IMG_EXIF` -> `CExifDialog`, `dialogs.cpp`) calls
`EXIFGetInfoW` for a JPEG whose decoder holds an Exif block (267) - the path above, inside the
program's process. *Update Thumbnail* calls `EXIFReplaceThumbnailW`; since 135 it hands the Exif
block to `SalExifReplaceThumbnail` and `jpeg-data.c` keeps blocks raw - libexif parses nothing there.

### The new version, tried before choosing

The same harness against upstream `v0.6.26` (commit b2edc5a8adf4d1b79ce9413a9c9d8f3ab871c082,
2026-04-14; only `config.h` and `_stdint.h` added): every crafted input `ok`, 50,000 mutants
(seed 1) without a crash, 98 s.

`BL verify` recorded at 26410254.

## 2. Decisions of the run

See spec *Clarifications*: option (a); 0.6.26 instead of 0.6.25; Apple maker note not vendored;
local patches re-applied only where needed; highlight numbers compared.

## 3. Implementation

### The library (commits bb40cdd1, e1f804e2)

- `src/plugins/pictview/exif/libexif/` replaced by upstream `v0.6.26` `libexif/` as released
  (commit bb40cdd1 holds the pure upstream files, so `git diff bb40cdd1 e1f804e2` shows exactly
  the local patches). Not vendored: `apple/` (disabled upstream, `exif-data.c` does not call it),
  Makefiles, `.sym`, `.gitignore`. Kept: the local `_stdint.h`, `.clang-format`.
- Local patches re-applied (listed with the reason in `libexif/VENDORED.md`): `i18n.h` `_()` ->
  `TranslateText`; `exif-loader.c/.h` `exif_loader_write_file_w` (142, `_wfopen`); `exif-mem.c`
  `<crtdbg.h>` (Debug maps allocations). Not re-applied: the 132 IFD1 offset guard (upstream since
  0.6.21 - proved below), the per-file warning pragmas (moved to `exif/config.h` as one
  `#pragma warning(disable : 4267 4244 4018)`: 0 warnings of the exif project), `b` -> `b2`
  (upstream renamed the variables).
- `exif.vcxproj` / `.filters`: `exif-gps-ifd.c/.h`, `exif.h`, `exif-system.h`,
  `exif-data-type.h` added.
- `EXIF_DLL_VERSION` 8 -> 9 (`exif.h`), `VERSION 9.0` (`exif.def`). `dumpbin /exports`: the same
  eight names and ordinals 1-8 as the EXIF.DLL of the 0.6.0 release (contract
  `contracts/exif-dll-exports.md`).

### The 132 guard is upstream

`make_cve_inputs.py` case `ifd_offset_wrap` (IFD 0 offset near 4 GB): pristine 0.6.20
(`%TEMP%\tc_libexif\out_raw020`) **access violation** in `exif_get_sshort`; pristine 0.6.26
(`out_raw026`, no local patch) `ok`; the tree `ok`.

### Finding fixed on the way: the stored Exif highlight numbers (severity 5)

PictView stores the user's highlighted Exif entries by number (`tag + 0x5678`, `+ 0x1000` per
repeated value of a Canon array tag; `exif.c` `EnumExifData`). 0.6.21+ lists more Canon array
values (titles for positions 0.6.20 skipped), so the old counter rule shifted the numbers of the
later values: `result_listings_oldrule.txt` **TITLE 88, LOST 12** (the same number now names
another entry). Fix: the pure rule `src/common/salexifnoteid.h` (`SalExifNoteNumber`) counts only
the values 0.6.20 titled (its Canon tables are emulated in `SalExifCanonTitledV020`); a value only
the new library lists gets `0x40000000 | tag << 13 | position` (never one of the old numbers;
below 2^31 since review 1 - see *Review*).
`saltests` `TestExifNoteId485` (old rule vs new rule over a Canon block with the 0.6.20 and the
0.6.26 lists; negative control `counted = titled;` -> 8 failures). After: `result_listings.txt`
**TITLE 4, LOST 5, NEW 178, VALUE 38, same 3,566** of 3,613 old entries.

The remaining differences, each explained (upstream changes, not regressions of the numbering):
- TITLE 4: `FNumber` -> `F-Number` (x3, upstream title), Nikon `Serial Number` -> `Serial Number 2`
  (upstream names the second serial tag).
- LOST 5: four Canon focal-length values of `28-hex_value.jpg` whose entry has an invalid format -
  0.6.26's Canon loader rejects the entry (the validation that is the point of the update); `Gamma`
  in IFD 0 of `87_OSError.jpg` - upstream b4322b1 moved `EXIF_TAG_GAMMA` to the Exif IFD (Exif 2.3).
- VALUE 38: shutter speed rounding (1/49 -> 1/50), Exif version text 2.32, Copyright editor part
  `[None]`, a trailing space dropped from Preview Length / Start and Object Distance.
- NEW 178: values 0.6.20 did not list (Canon array positions, new tags).

### Checks of the implementation

| What | Command | Result |
|---|---|---|
| crafted inputs, ASan | `probe/run_crafted.ps1` (harness of `build_harness.ps1`) | before `result_harness_before.txt` **PASS 4 / CRASH 6**; after `result_harness_after.txt` **PASS 10 / CRASH 0** |
| mutation fuzzing | `probe/run_fuzz.ps1`, 4 seeds x 250,000 mutants over the 91 photos + control | before `result_fuzz_before.txt` crash at iteration 1033 / 260 / 14 / 123; after `result_fuzz_after.txt` **1,000,000 mutants, no crash** (~730 s per seed) |
| listings | `probe/compare_listings.py` (harness `list` vs `list485`) | above |
| GUI, Exif window on crafted photos | `probe/pv485_probe.ps1` (fixtures `mkfix485.py`) on the hidden desktop | EXIF.DLL of the 0.6.0 release: `result_before.txt` **PASS 4, FAIL 4** (rational: exit 0xC0000409; nikon: divide-by-zero bug report; xp reads past silently); the tree: `result_after.txt` **PASS 8, FAIL 0** (EXIF.DLL 1.0.09) |
| 132 thumbnail writer | `specs/132-.../probe/exifdll_measure.py` with the tree's EXIF.DLL | `regress_exifdll132.txt` identical to 132's `exifdll_result.txt` (0 losses) |
| 132 Update Thumbnail | `thumb132_probe.ps1 -Expect fixed -UniRoot D:\tc485_uni` | `regress_thumb132.txt` **PASS 20, FAIL 0, NOT DRIVEN 0** (the 142 wide-name rows ran) |
| 267 rotation + Exif window | `pv267_probe.ps1 -RealRoot %TEMP%\tc_libexif\samples` | `regress_pv267.txt` **PASS 80, FAIL 0, NOT DRIVEN 0** (as 267's `result_after.txt`); the Exif window of the real photos lists Canon 108 tags (267: 89), Nokia 31 (28), Kodak 54 (54) - the new library's additional entries |
| third-party notices | `python tools/check_third_party_notices.py` | OK (`doc/third_party.txt`: version 0.6.26, Niedermann and Lewin added) |
| encoding guard | `python tools/check_encoding.py --strict` | TOTAL: 0 |
| saltests | `saltests.exe` | 658,812 checks, 0 failed (after review 1: 658,900) |

Registry of the product: every GUI run restored, identical (SHA-256 CE9EBE7F...).

### Translations

No UI string, menu or dialog changed: no `.slt` refresh.

## Review

### Review 1 (independent agent, refute-first)

Re-measured on its own: crafted inputs main 6 crashes / branch 10 of 10 ok; 3 x 120,000 mutants on
new seeds (17, 29, 41) without a crash; `bb40cdd1` byte-identical to `git archive v0.6.26 libexif`;
the 132 guard upstream (`exif-data.c`); exports and project list; 132's `exifdll_measure.py`
identical; the listing comparison reproduced (and the old-rule negative control TITLE 88 / LOST 12).

- **MUST 1 - fixed.** A number only the new library gives was `0x80000000 | tag << 15 | position`;
  PictView stores the highlights with `sprintf("%u")` (`pictview.cpp`, the save of
  `ExifHighlights`) and reads them with `_ttoi` (the load), which clamps everything above INT_MAX
  to 0x7FFFFFFF: such a highlight was gone after a restart (69 listed entries of the 91 photos).
  Now `SALEXIFNOTE_NEW` 0x40000000, the tag shifted by 13, positions clamped at 0x1FFF - the
  largest number 0x5FFFFFFF. saltests: every number of the Canon test block survives `%u` ->
  `atoi`, the largest number checked; negative control (the old encoding) -> 13 failures; with the
  fix 658,900 checks, 0 failed. Listing comparison redone with the fixed rule
  (`build_harness.ps1 -Rule485`, now with absolute paths): unchanged totals (LOST 5, NEW 178,
  TITLE 4, VALUE 38); the largest number over the 91 photos 1,075,445,760.
- NOTE 2 / 3 (a Canon tag repeated as two entries in a row keeps counting positions; a Canon
  entry 0.6.26 drops while 0.6.20 counted it could shift a later counter number) - no real photo
  of the 91 has either (the one dropped entry is not followed by an array), only crafted blocks;
  severity 2: Inbox item `pictview-exif-highlights-crafted-canon-maker-notes-can-give`.
- NOTE 4 - fixed: `config.h` silenced C4267 / C4244 / C4018 also for the two libjpeg files that
  carry Tandem Commander code; they now restore the warnings (`#pragma warning(default : ...)`)
  - in `jpeg-data.c` below `<libexif/i18n.h>`, which includes `config.h` again (review 2); the
  build shows no warning.
- NOTE 5 (the GUI probe cannot see the silent XPTitle over-read; the ASan harness proves it) -
  already said in section 3; nothing to do.

### Review 2 (independent agent, refute-first, with review 1's findings)

No MUST. Re-measured on its own: crafted inputs main PASS 4 / CRASH 6, branch 10 / 0; seed 977
60,000 mutants on the branch without a crash, main crashes at iteration 353; the vendored tree
against `v0.6.26`; the listing comparison (TITLE 4 / LOST 5 / NEW 178, no number above 2^31); the
consumers of the highlight numbers enumerated (`pictview.cpp` store / load, `dialogs.cpp`
`GetHighlightIndex`, `ToggleHighlight`, custom draw, the XP range 0x9C9B-0x9C9F): the new range
0x40000000-0x5FFFFFFF survives `_ttoi`, is never in the XP range and never an old number; the
5000-byte store buffer still fits; no symbol defined twice under `/FORCE:MULTIPLE`.

- SHOULD 1 - fixed: in `jpeg-data.c` the warning restore stood before `#include <libexif/i18n.h>`,
  which includes `config.h` (no include guard) again, so the disable applied to the file's code.
  The restore now follows that include. Check: a copy of `jpeg-data.c` with an appended
  `int i = size_t; short k = double;` compiled with `cl /W3` gives C4267 and C4244 (before the
  move: no warning, the reviewer's reproduction); `build.cmd` BUILD SUCCEEDED without warnings.
- NOTE 2 (a Canon tag again later restarts the position: a new-only value can share a number with
  the first run) - crafted only; added to the Inbox item of review 1's NOTE 2 / 3.
- NOTE 3 (closing records not yet written) - step 8 of the run.
