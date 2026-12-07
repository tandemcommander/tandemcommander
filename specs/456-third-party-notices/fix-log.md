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
| M1 | WebView2 SDK loader | mdview, codeview (review: not the core) | Microsoft BSD-3 style | its own text (the notice points to `src\...`) |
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

## Review

### Round 1 (refute-first agent, at 77c22baa) - 5 MUST, 3 SHOULD, 3 NOTE

| # | Finding | What was done |
|---|---|---|
| MUST 1 | the 17 npm packages esbuild bundles into `engine.js` (`@shikijs/vscode-textmate` - Microsoft; `hast-util-to-html`, `property-information` and 11 more - Titus Wormer; ...) have no notice in the packages | `build_notices.py` rebuilds the bundle from the same entry as `build_web.py` with esbuild's metafile, maps its inputs to packages and writes each package's licence file verbatim (17 sections); it refuses when the rebuilt bundle differs in size by more than 2 % (a rebuild is not byte-identical: `build_web.py` pins only the top-level packages; measured 686 bytes of minified names). `Engine-JS-SHA256:` records `engine.js`; the check fails when it changes (test `test_engine_bundle_changed`) |
| MUST 2 | libssh2 files with their own notices and terms (Blowfish - Niels Provos, BSD; bcrypt_pbkdf - Ted Unangst; ChaCha20-Poly1305 - Damien Miller; the CNG backend - Marc Hoersken; holders COPYING lacks) | `tools/build_vendored_notices.py` writes `doc/license/libssh2_file_notices.txt`: the opening comment of every libssh2 file the SFTP project compiles plus their `#include "..."` closure (50 files, 30 distinct notices; the inactive crypto backends `openssl` / `libgcrypt` / `mbedtls` / `os400qc3` left out - the plugin defines `LIBSSH2_WINCNG`); the check recomputes it (tests: stale, missing, inactive backend not listed); the libssh2 entry names the file |
| MUST 3 | `src/md5.cpp` (Find's duplicate search, `logo.cpp`) is Abzug's C++ translation of RSA's MD5 with the notices removed; RFC 1321 asks derived works to be identified | new entry *MD5 (RSA Data Security)*: "derived from the RSA Data Security, Inc. MD5 Message-Digest Algorithm" with the RFC 1321 licence statement |
| MUST 4 | the Info-ZIP entry names only explode / unshrink; `unreduce.cpp`, `inflate.cpp` (Mark Adler, c16b), `deflate.cpp` / `trees.cpp` / `bits.cpp` (Zip) and TAR's gunzip are Info-ZIP derived too | the entry names them all, marks them modified and not an Info-ZIP release, and says honestly which files still state their licence. The licence those headerless files came under is not established (UnZip's old `unreduce.c` had Samuel H. Smith's restrictive terms): severity 6 -> decision item `establish-the-licence-of-the-info-zip-derived-reduce-decoder` (review:456) |
| MUST 5 | "Portions of the PictView plugin licensed from Jan Patera" is untrue at HEAD: his PVW32Cnv engine was removed in 006 (`pictview.cpp` `LoadPictViewDll`), the plugin uses WIC | entry rewritten: portions (the engine interface `PVW32DLL.h`) written by Jan Patera, his engine not included; copyright line kept (`lang.rc` About box) |
| SHOULD 1 | CHANGELOG "names every third-party part the packages contain" overclaims | reworded to "names the third-party parts the audit of this release found", the new files and both decision items named |
| SHOULD 2 | a reference wrapped right after a folder's backslash escapes the check | the check joins a line ending in `\` with the next before scanning (test `test_reference_wrapped_after_folder_separator`) |
| SHOULD 3 | Apache-2.0 section 4(d): NOTICE files of the 24 Apache grammars' upstream projects | probed NOTICE / NOTICE.txt / NOTICE.md at each pinned revision (2026-12-07): three have one (actionscript-3 - Bowler Hat LLC, kdl - Kat Marchán, smithy - Amazon); stored verbatim in `manual-licence-texts.json` (`apache_notices`), appended to their blocks; the generator refuses a stored NOTICE for an asset not shipped |
| NOTE 1 | M1 said the core links the WebView2 loader | corrected: mdview and codeview only |
| NOTE 2 | TAR carries its own bzip2 1.0.5 (1996-2007) | the bzip2 entry names both versions and years (`bzlib_private.h` of each) |
| NOTE 3 | TAR's `gzip/gunzip.cpp` and `src/color.cpp` unnamed | gunzip is Adler's inflate: named in the Info-ZIP entry; `color.cpp` is an algorithm sample from a Microsoft KB article (Q29240) cited by URL, no licence or notice in it - nothing to reproduce, recorded here |

Checks after the fixes: `check_third_party_notices.py` `OK (236 Code Viewer assets, 22 file references)`;
tests `Ran 22 tests ... OK`; `build_notices.py --check` `equal`; `build_vendored_notices.py --check`
`equal`; `check_licence_files.py` `OK - 19 licence files`; encoding guard `TOTAL: 0`; `test_bin_help.py`
OK; `.\build.cmd` and `.\build.cmd full release portable` `BUILD SUCCEEDED` (ZIP 648 files); ZIP audit
`evidence/zip-after-review1.txt` - 20 licence files, every reference resolves (the three `src/` source
locations as before), the ZIP's `codeview_third_party.txt` (601,768 bytes) and
`libssh2_file_notices.txt` equal the repository's; installer probe `-Label 456b`
`evidence/installer-licence-probe-review1.txt` - `L2 ZIP set 19, installed 19`, `SUMMARY 456b: 0 FAIL`
(registry exported before; R1 unchanged).

### Round 2 (refute-first agent, at d397aee4) - 1 MUST, 1 SHOULD, 5 NOTE

Round 1's fixes confirmed (generator reproducible from a fresh npm install, negative control on
main's notice fails with the item's three defects, the 24 Apache grammars' NOTICE probe repeated,
the libssh2 set complete, a scan of the core and every `on` plug-in found nothing else that needs a
licence text).

| # | Finding | What was done |
|---|---|---|
| MUST 1 | 13 language modules that shipped grammars only embed (six Angular templates - MIT, Google; `cpp-macro`, `jinja-html`, `markdown-nix`, `markdown-vue`, three Vue modules) ship in `codeview.spl` (`web/shiki/langs/`, 237 modules) without a block of their own; the generator and the check counted only the 224 grammars of the manifest; build_web.py's licence audit never saw them (gap since 070) | the shipped set is every `langs/*.mjs` less the manifest's licence stubs (`check_third_party_notices.shipped_grammar_modules`, used by both); the generator gives each embedded module its upstream block (licence and source from tm-grammars' `injections` metadata, "embedded by ...") and **refuses one whose licence build_web.py's `COMPATIBLE` would not ship** (closes the 070 gap for the notices' path). Negative control: the check on the previous notice prints the 13 modules, `FAILED - 13 finding(s)`; now `OK (249 Code Viewer assets, 22 file references)`; tests `test_embedded_module_without_notice`, `test_embedded_modules_counted`, `test_licence_stub_is_not_an_asset` (25 tests OK); `build_notices.py --check` `equal`. The notice's and CHANGELOG's counts corrected |
| SHOULD 1 | `unshrink.c` (1.21, 1995) refers to UnZip 5.20's copying terms, not the Info-ZIP license | `doc/third_party.txt` says so; the decision item lists unshrink among the files whose licence is not established |
| NOTE 1 | docstring said "byte-identical" for the rebuilt bundle | corrected (2 % size tolerance) |
| NOTE 2-5 | the "source of every part" sentence vs the VC++ runtime / WebView2 loader lib; the Git Client's embedded Fluent icons; a stale Dement quantization string in PictView's `lang.rc2`; two MSDN snippets and musl in `onig.wasm` | not done - the maintainer ended the run here (below); all low risk, recorded for a later pass |

**The maintainer ended the review loop after round 2** (2026-12-07, in the session: finish the run
in the state reached, no further rounds). So no third review ran, and the packages were not
rebuilt after the round-2 change. The change is text only: both packages copy `doc/license/*.txt`
and `doc/third_party.txt` at build time, and `build.cmd` runs the check, which passes. The last
built ZIP and installer (round-1 state, `evidence/zip-after-review1.txt`,
`evidence/installer-licence-probe-review1.txt`) carry the earlier `codeview_third_party.txt`; the
next `build.cmd dist` carries the new one.
