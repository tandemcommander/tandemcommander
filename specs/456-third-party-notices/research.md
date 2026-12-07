# Research - 456 third-party notices

## R1 Where the licence texts go

- **Decision**: `doc/license/*.txt`.
- **Rationale**: `make_portable_zip.licence_files()` takes every `doc/license/*.txt` and the installer
  installs `..\doc\license\*.txt`; `tools/check_licence_files.py` (441) keeps the two equal. A new
  file there reaches both packages with no script change.
- **Alternatives**: a per-plug-in licence file next to the plug-in (e.g. `plugins\codeview\`) -
  rejected: the notice would point into two places, and the 441 list does not cover plug-in folders.

## R2 Source of the canonical licence texts

- **Decision**: the SPDX licence list (`spdx/license-list-data`, `text/<id>.txt`) for Apache-2.0,
  MPL-2.0, MS-PL and Info-ZIP; vendored texts copied byte for byte from the vendored source
  (WebView2, md4c, libssh2, bzip2).
- **Rationale**: SPDX texts are the reference texts used by license scanners; the vendored ones are
  what the upstream project ships with the exact code we compile.
- **Alternatives**: the Apache text embedded in tm-grammars' NOTICE (reformatted, indented) -
  rejected as the standalone text.

## R3 The Code Viewer's grammars and themes

- **Decision**: generate `doc/license/codeview_third_party.txt` from the pinned packages' NOTICE files
  (`tm-grammars/NOTICE`, `tm-themes/NOTICE`): for every shipped asset of
  `src/plugins/codeview/web/licence-manifest.json` the upstream block is copied verbatim (a block that
  covers several files is copied once); the 9 TextMate-permissive grammars, absent from the upstream
  NOTICE, take their text from `tools/codeview/manual-licence-texts.json` (fetched once from the pinned
  URLs of `resolved-licences.json`, stored so the generator works offline after the npm install).
- **Rationale**: the upstream NOTICE holds each asset's own licence text with its copyright lines,
  which MIT / BSD / ISC require and the manifest lacks. Measured: the NOTICE covers 227 of the 236
  shipped assets; the 9 others are the manual resolutions.
- **Parsing trap**: a licence text inside a block can contain lines of `=` (LLVM's notice, markdown
  headings); a block starts only at a line of `=` (20 or more) **followed by a `Files:` line**.
- **Alternatives**: ship `licence-manifest.json` - rejected: it has no copyright lines or texts.

## R4 The regular-expression engine

- **Decision**: name vscode-oniguruma 1.7.0 (MIT, Microsoft) and Oniguruma 6.9.5 (BSD-2-Clause,
  K.Kosako) with their verbatim texts (`LICENSE.txt`, `NOTICES.txt` of the npm package) in the Code
  Viewer notice file, and record the engine's SHA-256 there; the check compares it with the WebAssembly
  module inlined in the shipped `engine.js`.
- **Rationale**: measured byte-identical (sha256 `fd885c2d12e5951e...`, 466,610 bytes) to
  `vscode-oniguruma@1.7.0/release/onig.wasm`; the binary's own banner says
  "Oniguruma %d.%d.%d : Copyright (C) 2002-2018 K.Kosako". BSD-2-Clause clause 2 requires the notice
  in the documentation of a binary distribution.

## R5 Other parts of shipped binaries

| Part | Where | Licence | Obligation | Done |
|---|---|---|---|---|
| WIL | only `src/tserver` (trace server, not shipped); peviewer does not include it | MIT (Microsoft) | - | not named (corrected during the implementation) |
| M. B. Allen diff | filecomp (shared/lukas/diff.h) | MIT | notice | entry with copyright + MIT text |
| Info-ZIP code | zip.spl (explode.cpp, unshrink.cpp) | Info-ZIP | text with binaries; altered versions marked | entry + text |
| AGG 2.4 portion | nanosvg (core) | AGG (notice in all copies) | copyright line | line in nanosvg entry |
| WTL 10 | portables | MS-PL | text; compatibility question | entry + text; decision item |
| libssh2 | sftp | BSD-3 | full notice | `libssh2_license.txt` (COPYING) |
| bzip2 | tar, uniso | bzip2 (BSD-like, no binary clause) | none required | text added |
| Gladman AES/SHA1 | zip, core crypto | BSD-like or GPL alternative | GPL applies | entry says so |
| fmt | none (no shipped binary includes it) | - | - | not named |
| TWAIN headers | pictview | header definitions | - | not named (interface definitions only) |
| SpriteSheetPacker | portables/res (a build tool, not shipped) | - | - | not named |

## R6 Entries for parts not shipped

- cmark-gfm, github-markdown-css: the ieviewer plug-in, removed with its source by feature 007 -
  **removed**.
- Multimedia Viewer (Tomas Jelinek), CHMLIB (UnCHM), the UnRAR plug-in (Alexander Roshal): code in
  the tree, plug-ins `off` in `plugins.cfg` - **moved** to a closing section "not part of these
  packages"; the RAR decoder inside 7-Zip ships and keeps its restriction text in the 7-Zip entry.
- OpenSSL: the FTP plug-in loads `libeay32.dll` / `ssleay32.dll` only if a user puts them in its
  folder; no OpenSSL library is in either package - **corrected**.
