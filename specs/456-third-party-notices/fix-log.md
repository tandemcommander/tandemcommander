# Fix log - 456 third-party notices

Backlog item `the-third-party-notice-points-at-licence-texts-that-neither` (source review:441).
The maintainer's decision of 2026-12-07 extends it to the whole notice and every licence obligation
of a binary distribution (spec, *Maintainer decisions*).

## Measurement (at 2fb59501, before any change)

What was run:

- the copyright scan of every source of a shipped module (plug-ins `off` in `plugins.cfg`,
  `saltests` and `node_modules` left out): `evidence/copyright-scan.txt`;
- the licence files of the published 0.4.0 portable ZIP: `evidence/zip-0.4.0-licence-files.txt`
  (`LICENSE.txt`, `doc/third_party.txt`, `doc/license/` bsd3, gpl, gpl3, lgpl21, mit, zlib,
  7zip_license, `iconsets/fluent/LICENSE-fluent.txt` - nothing else);
- the pinned npm packages of `tools/codeview/pins.json` (`tm-grammars` 1.32.8, `tm-themes` 1.12.9,
  `@shikijs/*` 4.4.3) and `vscode-oniguruma` 1.7.0 installed into a scratch folder
  (`npm install --ignore-scripts`), their NOTICE files compared with
  `src/plugins/codeview/web/licence-manifest.json`: `evidence/notice-coverage-before.txt`;
- the WebAssembly module inlined in `src/plugins/codeview/web/shiki/engine.js` decoded and hashed:
  `evidence/engine-wasm-identity.txt` - 466,610 bytes, sha256 `fd885c2d12e5951e...`, identical to
  `@shikijs/engine-oniguruma/dist/wasm-inlined.mjs` and to `vscode-oniguruma/release/onig.wasm`;
  its strings hold "Oniguruma %d.%d.%d : Copyright (C) 2002-2018 K.Kosako".

Findings (each is a licence obligation of the packages, or a wrong statement of the notice):

| # | Part | Shipped in | Licence | What is missing |
|---|---|---|---|---|
| M1 | WebView2 SDK loader | mdview, codeview, core | Microsoft BSD-3 style | its own text (the notice points to `src\...`) |
| M2 | md4c | mdview | MIT | its file (notice points to `src\...`) |
| M3 | 236 Code Viewer grammars / themes | codeview | MIT 196, Apache-2.0 24, TextMate 9, MPL-2.0 3, BSD-3 2, BSD-2 1, ISC 1 | every copyright notice and text; the Apache-2.0 and MPL-2.0 texts; MPL source location (the notice points to the manifest, "part of the source distribution") |
| M4 | Oniguruma 6.9.5 + vscode-oniguruma 1.7.0 | codeview (engine.js) | BSD-2-Clause + MIT | not named at all; BSD-2 clause 2 requires the notice with binaries |
| M5 | ~~WIL~~ | - | MIT | **withdrawn** during the implementation: no shipped module includes WIL (`grep -rln 'wil::\|wil/' src` finds only `src/tserver/openedit.cpp`; the trace server is not in the packages; `peviewer/pefile.cpp` only names a blog of "joshwil") |
| M6 | M. B. Allen diff | filecomp | MIT | not named |
| M7 | Info-ZIP code (explode, unshrink) | zip | Info-ZIP | not named; its licence requires its text with binaries and altered versions marked |
| M8 | AGG 2.4 portion | nanosvg (core) | AGG notice | copyright line not named |
| M9 | WTL 10 | portables | MS-PL | not named, no text; compatibility with GPL is a question |
| M10 | libssh2 | sftp | BSD-3 | the notice lists fewer holders than COPYING (Markus Friedl, Microsoft missing; years) |
| M11 | cmark-gfm, github-markdown-css | nothing (ieviewer removed in 007) | - | entries for code that is gone |
| M12 | Multimedia Viewer, CHMLIB, UnRAR plug-in | nothing (`off`) | - | presented as shipped |
| M13 | OpenSSL | nothing (FTP loads user-provided DLLs only) | - | "can utilize" without saying none ships |
| M14 | the notice itself | both | - | titled "Open Salamander Third Party Software Notices"; WebView2 "not distributed with Open Salamander" |

Not a finding: bzip2 (no binary clause), zlib / pnglite / nanosvg (zlib), Gladman (GPL alternative),
SQLite, LibTomCrypt (public domain), fmt (no shipped binary includes it), 7-Zip (its shipped
`License.txt` covers LZFSE, Zstd, xxHash), TWAIN headers (interface definitions), SpriteSheetPacker
(a build tool under `portables/res`, not shipped).

NOTICE coverage: 227 of 236 shipped assets have their verbatim block in the upstream NOTICE files;
the 9 TextMate-permissive grammars (abap, applescript, erb, logo, mipsasm, po, ssh-config, toml,
yaml) do not - their texts were fetched from the pinned URLs of `tools/codeview/resolved-licences.json`
(a permission text without an attribution requirement). Parsing trap: upstream licence texts
contain lines of `=` (LLVM's notice) - splitting at every such line produced 11 bogus blocks; a
block starts only at a `=` line followed by `Files:`.

Licence texts fetched (canonical SPDX list, `spdx/license-list-data` `text/<id>.txt`): Apache-2.0
10,280 bytes, MPL-2.0 16,727, MS-PL 2,663, Info-ZIP 3,171.

## Work

Expected read with the maintainer's scope decision applied (the whole notice and every licence
obligation of a binary distribution, not only the three texts the item names).

1. **Licence texts** (`doc/license/`, both packages take every `*.txt` there - feature 441): the SPDX
   texts `license_apache2.txt`, `license_mpl2.txt`, `license_infozip.txt`, `license_ms-pl.txt`; the
   vendored texts byte for byte: `webview2_license.txt` (= `src/common/dep/webview2/LICENSE.txt`),
   `md4c_license.txt` (= `src/common/dep/md4c/LICENSE.md`), `libssh2_license.txt`
   (= `src/common/dep/libssh2/COPYING`, all its holders), `bzip2_license.txt`
   (= `src/common/dep/bzip2/LICENSE`).
2. **Code Viewer notices**: `tools/codeview/build_notices.py` writes `doc/license/codeview_third_party.txt`
   (577,401 bytes): Shiki's MIT notice (the five `@shikijs/*` / `shiki` packages carry the same text -
   the generator refuses otherwise), vscode-oniguruma's `LICENSE.txt` and `NOTICES.txt` (Oniguruma,
   BSD-2-Clause, K.Kosako), and for each shipped asset the verbatim upstream NOTICE block (227) or the
   stored text of `tools/codeview/manual-licence-texts.json` (9 TextMate-permissive grammars, the
   whole licence file at the pinned URL, fetched 2026-12-07). `Engine-SHA256:` records the engine; the
   generator refuses when the installed `onig.wasm` differs from it.
   Reproducible: `--check` against the scratch work folder - `equal`; a fresh run without `--work`
   (a new npm install of the pinned packages from the registry) - `equal`.
3. **`doc/third_party.txt` rewritten** (M1-M14): Tandem Commander title and an introduction (licence,
   where the texts are, where the source is); every reference is a file the packages carry
   (`doc\license\...`, `iconsets\fluent\LICENSE-fluent.txt`); new entries Info-ZIP (marked as
   modified, not an Info-ZIP release, licence "2000-Apr-09 or later" as its source header says),
   M. B. Allen diff (MIT), WTL (MS-PL), Visual C++ runtime, the Code Viewer section (Shiki,
   vscode-oniguruma, Oniguruma with copyright, Apache-2.0 / MPL-2.0 texts, the MPL source statement:
   unmodified, in source form in `codeview.spl`, in the product's source and at the upstream
   addresses); AGG line in the NanoSVG entry; Spencer's permission text and the mark "modified";
   Gladman under the GPL alternative his licence offers (each of his files carries it), the
   public-domain SHA-1 named; libexif as LGPL 2.1 with its source location; zlib 1.2.11 (1995-2017)
   and bzip2 (1996-2010) with their real users (core, TAR); UnCAB names the Windows Cabinet library
   (`fdi.h` of the SDK, `cabinet.dll` not distributed); SQLite as `utils\sqlite.dll`; cmark-gfm and
   github-markdown-css removed (ieviewer gone since 007); Multimedia Viewer, CHMLIB / UnCHM, UnRAR
   plugin and OpenSSL (loaded from `utils\` only when a user puts the DLLs there,
   `src/plugins/ftp/ssl.cpp` `InitSSL`) in a final section *Not part of these packages*.
   Measured and not named: `sfx7zip` (built to `build\sfx7zip\`, not in the Release tree); the ZIP
   SFX sources (own code); 7-Zip's WinZip-AES (`WzAes.cpp` is not in `7za.dll.vcxproj`, sentence
   dropped); WIL (M5 withdrawn); the EZB / ISZ credit is kept as received (the ISZ reader is the
   Open Salamander Authors' code; removing a credit is the riskier error).
4. **Check** `tools/check_third_party_notices.py`, run by `build.cmd` after the 441 check: every
   shipped asset in exactly one generator block, no excluded asset, the engine hash, every `doc\` /
   `iconsets\` reference carried by the packages (the list of `licence_files()` plus the
   `src\res\iconsets` texts the build copies), no `src\` path to a licence text (a reference
   wrapped over two lines is found: the text is scanned with line breaks as spaces).
   **Negative control on the old notice** (before step 3): the check printed
   `third_party.txt:117: src\common\dep\md4c\LICENSE.md`, `:135: src\common\dep\webview2\LICENSE.txt`,
   `:156: src\plugins\codeview\web\licence-manifest.json - a licence text must be a file the
   packages carry`, `FAILED - 3 finding(s)` - exactly the item's three defects. A first version that
   matched only `see <path>` on one line passed the old notice (`OK, 5 file references`): the paths
   are wrapped after "see"; fixed before use.
5. **Tests** `tools/test_check_third_party_notices.py`: 17 tests, OK - the tree and a copy pass; each
   rule broken in a copy fails with its message (an asset renamed, an asset dropped from a shared
   block, an excluded asset listed, an asset in two blocks, the engine hash changed, the engine line
   missing, the notice file missing, a licence file removed, the wrapped `see src\...LICENSE.md` of
   the item, the manifest reference, an icon licence missing; a source folder that is not a licence
   text passes); the generator's parser does not split at `=` lines inside a licence text.
6. **Decision item** `decide-how-the-portables-plugin-may-ship-wtl-under-the` (measure:456): MS-PL is
   GPL-incompatible by the FSF; the notice meets MS-PL's own terms, the compatibility is the
   maintainer's (spec Clarifications).
7. `PRIVACY.md` *Installing and uninstalling* ("`LICENSE.txt` and the `doc` folder") stays true; no
   change.

## Verification

| Check | Command | Result |
|---|---|---|
| encoding guard | `python tools/check_encoding.py --strict` | `TOTAL: 0 finding(s)` |
| licence sets (441) | `python tools/check_licence_files.py` | `OK - 18 licence files, the same in the installer and the portable ZIP` (was 10) |
| the new check | `python tools/check_third_party_notices.py` | `OK (236 Code Viewer assets, 21 file references)` |
| its tests | `python -m unittest tools/test_check_third_party_notices.py` | `Ran 17 tests ... OK` |
| `--help` of `bin/` | `python tools/test_bin_help.py` | OK |
| generator reproducible | `build_notices.py --check` (scratch work folder; and a fresh npm install without `--work`) | `equal`, `equal` |
| Debug build | `.\build.cmd` | `BUILD SUCCEEDED`; both licence checks in its log |
| Release portable + ZIP | `.\build.cmd full release portable` | `BUILD SUCCEEDED`, `make_portable_zip: OK - ...-0.4.0-x64-portable.zip (647 files)` |
| ZIP content (SC-001) | `zipaudit.py` (scratch) on the ZIP: `evidence/zip-after-licence-audit.txt` | 19 licence files (the 18 of the list + `iconsets\fluent\LICENSE-fluent.txt`); every `doc\` / `iconsets\` / `plugins\` / `utils\` reference of the ZIP's `doc\third_party.txt` resolves inside the ZIP; the three `src/...` mentions are source-code locations named as such (TC-PATCHES.md, the MPL grammars' source, libexif's source); the ZIP's `codeview_third_party.txt` equals the repository's (577,401 bytes) |
| installer (SC-002) | 441 probe on the hidden desktop, `-Label 456`: `evidence/installer-licence-probe.txt` | `C0 L4 L1 L2 L3 U1 U2 R1 PASS`, `L2 ZIP set 18, installed 18`, `SUMMARY 456: 0 FAIL`; registry backed up before (not needed: R1 unchanged) |
| the item, repeated | the old notice's three defects | none: no `src\` licence path, the Code Viewer list ships as `doc\license\codeview_third_party.txt` |

Before / after (the published 0.4.0 ZIP against this build): licence files 10 -> 19; Code Viewer assets
with their copyright notice in the package 0 -> 236; third-party parts in shipped binaries not named:
Oniguruma, vscode-oniguruma, Info-ZIP, Allen diff, AGG, WTL, the VC++ runtime -> none.
