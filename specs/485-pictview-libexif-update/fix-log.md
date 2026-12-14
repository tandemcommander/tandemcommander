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
