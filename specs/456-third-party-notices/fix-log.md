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
| M5 | WIL | peviewer | MIT | not named |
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
