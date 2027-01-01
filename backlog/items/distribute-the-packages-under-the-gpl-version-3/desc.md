---
title: Distribute the installer and portable edition under GPL version 3 or later
type: improvement
status: open
severity: 6
area: build-release
source: manual
who: agent
created: 2027-01-01
updated: 2027-01-01
verified: -
effort: M
feature: -
related: [decide-how-the-portables-plugin-may-ship-wtl-under-the, establish-the-licence-of-the-info-zip-derived-reduce-decoder]
depends-on: []
reason: -
---

# Distribute the installer and portable edition under GPL version 3 or later

## Problem

The packages say "GNU GPL version 2 or later". The SFTP plug-in is to be built with OpenSSL (next item), whose
licence, Apache 2.0, the FSF lists as compatible with version 3 of the GPL and not with version 2. A plug-in runs inside
the program and shares its data, which the FSF treats as one combined program, so the whole package has to go out under
version 3. Our sources are "version 2 or any later version", so this needs no consent of the other authors.

It is also due without OpenSSL: the Code Viewer already ships TextMate grammars under Apache 2.0, accepted in
`tools/codeview/build_web.py` only "via the or-later clause", while every text a user sees still offers version 2.

## Evidence

Measured at 7aba8553b (2027-01-01).

- Licences, read on 2027-01-01: https://www.gnu.org/licenses/license-list.html#apache2 ("compatible with version 3 of
  the GNU GPL ... not compatible with GPL version 2"); https://www.gnu.org/licenses/gpl-faq.html#GPLPlugins ("dynamically
  links plug-ins, and they make function calls to each other and share data structures ... a single combined program")
  and `#AllCompatibility` (code under "GPLv2 or later" may be combined under GPLv3).
- No source file of ours is "version 2 only": a search of `src`, `tools`, `setup`, `translations` for `GPL-2.0-only` /
  "version 2 only" finds nothing; 1,493 C and C++ licence lines in `src` say `GPL-2.0-or-later`.
- Apache 2.0 inside the packages today: `tools/codeview/build_web.py:41-52`, `doc/license/license_apache2.txt`.
- Places that state the licence of the program:

| Place | Now |
|---|---|
| `src/lang/lang.rc:649` (About) and its row in the 11 `translations/*/salamand.slt` | "Licensed under GNU General Public License version 2 or later" |
| `src/plugins/gitclient/lang/lang.rc2:668` `IDS_L_LICENSE` and the 11 `gitclient.slt` | "..., version 2 or later." |
| `setup/tandemcommander.iss:109` and `tools/portable/make_portable_zip.py` `licence_files()` | the packages' `LICENSE.txt` is the repository's `LICENSE` (version 2) |
| `doc/third_party.txt:3-5` | "version 2 or (at your option) any later version" |
| `tools/portable/README-portable.txt:58`, `README.md:345` | version 2 or later |
| `tools/winget/templates/locale.en-US.yaml.in:46` | `License: GPL-2.0-or-later` |
| `tools/sbom/sbom.py:212` | `GPL-2.0-or-later` for the program |
| `tools/release/release.py:100`, `.claude/skills/tandem-release/reference.md:204` | "GNU GPL v2 or later" in the release notes |
| `.specify/memory/constitution.md:178, 228-229`, `architecture/01-project-overview.md:37`, `architecture/04-dependencies.md:12, 117-123` | dependencies "MUST be GPLv2-compatible" |
| `setup/tandemcommander.iss:33`, `tools/codeview/build_web.py:14, 41, 123, 294` | comments and a policy text |

`doc/license/license_gpl3.txt` (the version 3 text) is already in both packages.

## Expected

- Both packages are offered under the GPL version 3 or later: `LICENSE.txt` in the installation and in the ZIP is the
  version 3 text, and About, the Git Client's About, `doc/third_party.txt`, the portable README, `README.md`, the winget
  template, the SBOM and the release-notes line say so, in all 11 languages, each text in its room.
- `README.md` and `doc/third_party.txt` say in one sentence that our own source files stay under "version 2 or later".
- The repository's `LICENSE` and the `SPDX-License-Identifier` lines of our sources do not change. Both GPL texts stay
  in `doc/license/`.
- The constitution and `architecture/04-dependencies.md` ask for GPLv3-compatible dependencies, with a new constitution
  version and the reason.
- `CHANGELOG.md` explains the change in plain words: nothing changes for using the program; who distributes it or a
  changed version follows version 3.
- Nothing already published (releases, old release notes, `tools/winget/manifests/0.1.*`) is rewritten.
- `tools/check_licence_files.py`, `check_third_party_notices.py`, `tools/sbom/sbom.py check`, `tools/test_translate_fit.py`
  and `tools/release/test_release.py` pass.

## Decisions

- The whole distributed package (installer and portable edition) goes under the GPL version 3 or later, not only the
  SFTP plug-in - OpenSSL (Apache 2.0) needs it and a plug-in and the program are one combined program (2027-01-01)
- Our own source files stay "GPL-2.0-or-later" - only what we build and distribute changes (2027-01-01)
- This is done before the SFTP plug-in is built with OpenSSL (2027-01-01)

## Approach

1. Repeat the search of the table at HEAD (`git grep -niE "gplv2|gpl-2|gpl v2|version 2 or"`, without the SPDX lines)
   and go through every hit.
2. Map `LICENSE.txt` of both packages to `doc/license/license_gpl3.txt` in `licence_files()` and in the installer's
   `[Files]` in one change: `check_licence_files.py` compares the two lists.
3. Change the two UI texts and run the two-stage `.slt` refresh for all 11 languages; the sentence differs only in the number.
4. Write a table "part - licence - compatible with GPLv3 - reason" for every shipped part of `tools/sbom/components.json`
   in the feature's `research.md`. Known answers: MIT, BSD, zlib, bzip2, ISC, public domain, Apache 2.0, MPL 2.0 and
   LGPL 2.1 or later fit; Gladman's AES allows "the GPL" without a version.
5. Look at the plug-in documentation: an outside plug-in that is "GPL version 2 only" does not fit any more.

## Notes

Questions that exist already today, under version 2 as well. This change neither makes nor solves them, and **they are no
reason to stop the run**; the table of step 4 names them as open:

- WTL (Microsoft Public License) in the Portables plug-in: the FSF calls it incompatible with the GPL of any version.
  Decision item `decide-how-the-portables-plugin-may-ship-wtl-under-the`.
- The Info-ZIP derived code of the ZIP plug-in: decision item `establish-the-licence-of-the-info-zip-derived-reduce-decoder`.
- The RAR decoder of 7-Zip with the unRAR restriction: accepted by the maintainer in feature 084.
- The Microsoft Visual C++ runtime DLLs beside the program: the FSF's FAQ (`#WindowsRuntimeAndGPL`) says a program may be
  linked to them but "You may not distribute these libraries in compiled DLL form with the program". No item exists yet;
  the ways out would be a static runtime or Microsoft's own redistributable. Found while this item was written.

The website is outside this repository: if it names the licence, the maintainer changes it at the release. This is an
engineering reading of the licences, not legal advice.

Severity 6: the next item cannot ship without it.

## Log

- 2027-01-01 — created (source manual)
- 2027-01-01 — maintainer decisions of 2027-01-01 recorded
- 2027-01-01 — moved to Next position 1
