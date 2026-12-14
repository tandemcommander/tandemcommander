# libexif in EXIF.DLL - vendored upstream release

| | |
|---|---|
| Upstream | https://github.com/libexif/libexif |
| Release | **libexif 0.6.26** (2026-04-14) |
| Tag / commit | `v0.6.26` / `b2edc5a8adf4d1b79ce9413a9c9d8f3ab871c082` |
| Licence | LGPL-2.0-or-later (upstream `COPYING` is the LGPL 2.1 text); see `doc/third_party.txt` |
| Vendored by | Tandem Commander feature 485 (2026-12-14); before it the tree held 0.6.20 of 2010 plus a few 2011 commits, without any CVE fix of 0.6.21 or later |

## What was copied

The folder `libexif/` of the tag, except:

- `apple/` - the Apple maker note module; upstream does not compile it (`exif-data.c`: "disabled
  until apple makernote can also be saved");
- `Makefile*`, `*.sym`, `.gitignore` - autotools files the MSVC project does not use.

Files of this folder that are not from upstream: `_stdint.h` (upstream generates it with
`configure`; the MSVC one of the old tree is kept), `.clang-format` (keeps the code unformatted),
this file. The build configuration `config.h` is EXIF.DLL's own (`..\config.h`).

## Local patches (search for "Tandem Commander")

| File | Patch | Why |
|---|---|---|
| `i18n.h` | `_()` is `TranslateText(String)` instead of `(String)` | EXIF.DLL's own translation table (`Translation.cpp`, `EXIFInitTranslations`) |
| `exif-loader.c`, `exif-loader.h` | `exif_loader_write_file_w` (and `<stddef.h>` for `wchar_t`) | feature 142: file names in any script and long paths (`EXIFGetInfoW`) |
| `exif-mem.c` | `#include <crtdbg.h>` | the Debug build maps `malloc` to the Debug CRT (`_CRTDBG_MAP_ALLOC`), so the plug-in's leak report names libexif's blocks |

Not re-applied, with the reason:

- feature 132's IFD 1 offset guard in `exif_data_load_data` (`offset > ds || ...`): upstream has the
  same check since 0.6.21 (`if (offset > ds || offset + 6 + 2 > ds) return;`, with `ds` capped at
  0xfffe); the crafted input `ifd_offset_wrap` of feature 485's harness proves it;
- the MSVC warning pragmas the old files carried: the same warnings (4267, 4244, 4018) are
  suppressed once in `..\config.h`, so the upstream files stay as released;
- `b` renamed `b2` in two Nikon cases of `mnote-olympus-entry.c`: upstream renamed those
  variables itself (`h`, `m`, `l` and `fs`, `fl`).

## Updating

Copy the new release's `libexif/` the same way, re-apply the patches above (diff this folder
against the tag first to see that nothing else changed locally), keep the file list of
`src/plugins/pictview/vcxproj/exif/exif.vcxproj` in step, raise `EXIF_DLL_VERSION` (`exif.h`,
`exif.def`), update this file and `doc/third_party.txt`, and run feature 485's harness
(`specs/485-pictview-libexif-update/probe/`).
