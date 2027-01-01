# Research - 571

## Decisions

- **Source of `LICENSE.txt`**: `doc/license/license_gpl3.txt`. Rationale: the text is there and ships already; one source for both
  packages. Alternative: replace the repository's `LICENSE` - rejected, it belongs to our sources (maintainer decision).
- **Winget `LicenseUrl` / `CopyrightUrl`**: the version 3 text in `doc/license` on `main`. Alternative: keep `LICENSE` - the entry would
  say version 3 and open version 2.
- **SPDX identifier of the packages**: `GPL-3.0-or-later` (SBOM, winget).
- **GPL-3.0-only assets of the Code Viewer**: still refused, because the offer is "version 3 *or later*".
- **Constitution**: 4.2.0 (MINOR: guidance materially changed; no principle redefined).

## Sources

- https://www.gnu.org/licenses/license-list.html#apache2, https://www.gnu.org/licenses/gpl-faq.html#GPLPlugins and
  `#AllCompatibility`: read for the backlog item on 2027-01-01, quoted there. During the run gnu.org did not answer
  (connection timeout, repeated attempts), so nothing more was read from it; the verdicts below that go beyond the item's
  "known answers" rest on the licence texts in the repository and are marked.
- `doc/license/license_gpl3.txt` sections 1, 5, 7, 14 (in the repository).

## Parts of the packages

Every part of `tools/sbom/components.json` that ships. "Fits" = may be combined into a package under GPL version 3 or later.

| Part | Licence | Compatible with GPLv3 | Reason |
|---|---|---|---|
| Our sources and Open Salamander's | GPL-2.0-or-later | fits | "or any later version" is used |
| 7-zip | LGPL-2.1-or-later | fits | LGPL 2.1 section 3 allows the GPL of a later version |
| 7-zip, the RAR decoder | LGPL with the unRAR restriction | **open** | a further restriction under version 2 and 3 alike; accepted by the maintainer in feature 084 |
| zlib | Zlib | fits | permissive |
| bzip2 | bzip2-1.0.6 (BSD-like) | fits | permissive |
| sqlite | blessing (public domain) | fits | no restrictions |
| libssh2 | BSD-3-Clause (single files BSD-2-Clause, ISC, MIT-like) | fits | permissive |
| libexif | LGPL-2.0-or-later | fits | "or later"; a DLL of its own with its source in the tree |
| info-zip | Info-ZIP | **open** | which version of the code, and so which terms, is not established: decision item `establish-the-licence-of-the-info-zip-derived-reduce-decoder` |
| pnglite | Zlib | fits | permissive |
| nanosvg | Zlib | fits | permissive |
| md4c | MIT | fits | permissive |
| gladman-aes | own BSD-like terms or "the GNU General Public License (GPL)" | fits | no version is named, so any may be chosen (version 3, section 14) |
| gladman-aes, its SHA-1 | public domain | fits | no restrictions |
| spencer-regex | Spencer-86 | fits | origin not misrepresented, changed versions marked: terms of section 7 c (read from the texts) |
| md5-abzug | RSA-MD | **open** | asks to name RSA "in all material mentioning" the software; section 7 b allows attributions in the material and in legal notices, this asks for more. Same under version 2 |
| allen-diff | MIT | fits | permissive |
| libtomcrypt | public domain | fits | no restrictions |
| isz-sdk | none found; "All Rights Reserved" | **open** | `doc/third_party.txt` says a part of the plug-in "utilizes the ISZ SDK"; whether that is its code or only the description of the format is not established, and no terms of the SDK are in the tree. Same under version 2 |
| fluent-icons | MIT | fits | permissive |
| wtl | MS-PL | **open** | the FSF calls it incompatible with the GPL of any version: decision item `decide-how-the-portables-plugin-may-ship-wtl-under-the` |
| webview2-sdk | BSD-3-Clause | fits | permissive; the runtime is a part of Windows |
| codeview-bundle: Shiki and its packages | MIT | fits | permissive |
| codeview-bundle: grammars and themes | MIT 196, TextMate-permissive 9, BSD 3, ISC 1 | fits | permissive |
| codeview-bundle: 24 grammars | Apache-2.0 | fits **only** version 3 | the reason this change was due without OpenSSL |
| codeview-bundle: bird2, hcl, terraform | MPL-2.0 | fits | MPL 2.0 section 3.3 names the GPL as a secondary licence |
| oniguruma | BSD-2-Clause | fits | permissive |
| vc-runtime | Microsoft distributable code | accepted | maintainer decision of 2027-01-01; version 3, section 1 (System Libraries) |
| twain-header | none found; "All rights reserved" | **open** | constants and structures of a public interface, no code; no terms in the header. Same under version 2 |
| Inno Setup (the installer's own program and the uninstaller) | its own terms | not judged | a separate program that carries ours and is not combined with it; it is in no list of parts (`components.json`, `doc/third_party.txt`), before this feature too |
| OpenSSL (next item) | Apache-2.0 | fits only version 3 | the reason of the order |

Parts of the source tree that no package contains (fmt, wil, openssl-headers, unrar, chmlib, sprite-sheet-packer) are not judged.

None of the open rows is made or solved by this change. WTL and Info-ZIP have their items; MD5, ISZ and TWAIN have one together since this feature: `decide-the-terms-of-md5-isz-sdk-and-twain-header`.

No source file of ours and no shipped part is "GPL version 2 only".

## Places

The item's table, plus what the repeated search found at 74c35bac6:

| Place | What |
|---|---|
| `src/plugins/codeview/web/licence-manifest.json` | the generated policy and 24 notices repeat the texts of `build_web.py` |
| `tools/winget/templates/locale.en-US.yaml.in` `LicenseUrl`, `CopyrightUrl` | open the version 2 text |
| `doc/third_party.txt`, paragraph on grammars not shipped | its reason is "GPL-3.0-only" |
| `specs/441-*/probe/installer_licence_probe.ps1`, `check_negatives.py`, `specs/447-*/probe/installer_probe.ps1` | compare `LICENSE.txt` with the repository's `LICENSE` |

Looked at and left: `release_notes/`, `tools/winget/manifests/0.1.*`, released sections of `CHANGELOG.md` (published); "open-sourced under
GPLv2" in `CHANGELOG.md`, `CLAUDE.md`, `architecture/01` (history); `tools/backlog-app/` (a developer tool, source licence, not shipped);
`help/src/hh/salamand/introduction_license.htm` (no manual is built, feature 548); `architecture/13` (a link to the FSF's FAQ).
