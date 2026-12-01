---
title: The third-party notice points at licence texts that neither package ships
type: bug
status: open
severity: 6
area: build-release
source: review:441
who: agent
created: 2026-12-01
updated: 2026-12-01
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# The third-party notice points at licence texts that neither package ships

## Problem

The third-party notice that the installer and the portable ZIP ship (`doc\third_party.txt`) refers the
reader to licence texts that are in the source tree only, never in an installation or the portable ZIP:
WebView2's own licence (`src\common\dep\webview2\LICENSE.txt` - a BSD-3-Clause style text with a
Microsoft-specific third clause; the shipped generic `doc\license\license_bsd3.txt` is not the same text),
md4c's `src\common\dep\md4c\LICENSE.md` (MIT - the generic `license_mit.txt` plus the copyright line in the
notice may be enough), and the per-asset licence list of the Code Viewer's grammars and themes
(`src\plugins\codeview\web\licence-manifest.json`, "part of the source distribution"). The notice also says
24 shipped grammars are under the Apache License 2.0, whose text neither package carries. A binary
distribution of BSD- and Apache-licensed parts is expected to carry their licence texts.

## Evidence

Found by the independent review of feature 441 (`specs/441-installer-licence-texts/fix-log.md`, section
*Review*, NOTE 2), at 688dda32: `doc/third_party.txt` lines 113-117 (md4c), 130-138 (WebView2), 150-170
(TextMate grammars, Apache 2.0 list). The shipped licence set is `tools/portable/make_portable_zip.py`
`licence_files()` = the installer's `[Files]` licence entries (`setup/tandemcommander.iss`, feature 441),
kept equal by `tools/check_licence_files.py` (run by `build.cmd`). `doc/license/` holds bsd3, gpl, gpl3,
mit and zlib only - no Apache 2.0 text.

## Expected

Every licence text the notice refers to as "see ..." is shipped in both packages (installer and portable
ZIP), or the notice names the shipped text instead; the Apache License 2.0 text is shipped when grammars
under it are shipped. The installer and the ZIP stay equal (`check_licence_files.py`), `PRIVACY.md`
*Installing and uninstalling* stays true (it names `LICENSE.txt` and the `doc` folder).

## Notes

- Not verified: whether the Code Viewer's `licence-manifest.json` must itself ship or whether the Apache
  text plus the notice's per-grammar list is enough - a licence judgement; when in doubt the conservative
  answer is to ship both texts (small files).
- Adding a file to `licence_files()` and to the installer's `[Files]` is the pattern of feature 441;
  the check fails the build when only one list gets it.

## Log

- 2026-12-01 — created (source review:441)
- 2026-12-01 — moved to Next position 1
