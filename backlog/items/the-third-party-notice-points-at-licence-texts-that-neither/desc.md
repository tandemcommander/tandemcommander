---
title: The third-party notice points at licence texts that neither package ships
type: bug
status: in-progress
severity: 6
area: build-release
source: review:441
who: agent
created: 2026-12-01
updated: 2026-12-07
verified: 2026-12-07 2fb59501
effort: S
feature: 456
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

## Decisions

- Scope: the whole third-party notice (`doc/third_party.txt`) and the licence texts of both packages (installer and portable ZIP) must satisfy the licence of every third-party part the default build ships - not only the three texts named in *Problem*. Whatever a licence requires of a binary distribution (its licence text, the copyright lines, NOTICE files, a source offer such as MPL-2.0's) is shipped in both packages; entries for parts that are no longer shipped are corrected or removed - the maintainer wants the packages licence- and legally correct before 0.5.0 (2026-12-07)
- The item is closed only after a complete re-check of the finished change (both packages built and inspected) and an independent review - maintainer (2026-12-07)

## Notes

- Not verified: whether the Code Viewer's `licence-manifest.json` must itself ship or whether the Apache
  text plus the notice's per-grammar list is enough - a licence judgement; when in doubt the conservative
  answer is to ship both texts (small files).
- Adding a file to `licence_files()` and to the installer's `[Files]` is the pattern of feature 441;
  the check fails the build when only one list gets it.

## Log

- 2026-12-01 — created (source review:441)
- 2026-12-01 — moved to Next position 1
- 2026-12-07 — added to Decisions
- 2026-12-07 — maintainer decision 2026-12-07: whole notice licence-correct for everything shipped; close after full re-check and review
- 2026-12-07 — moved to Next position 1
- 2026-12-07 — verified at 2fb59501: still present at 2fb59501: notice points at source-only texts (WebView2, md4c, codeview manifest), no Apache/MPL/Info-ZIP/MS-PL text, no Oniguruma, WIL, Allen diff entries; grammar copyright lines not shipped
- 2026-12-07 — run started, feature 456
