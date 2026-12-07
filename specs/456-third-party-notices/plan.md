# Implementation Plan: The packages carry every licence text and notice their third-party parts require

**Branch**: `456-third-party-notices` | **Date**: 2026-12-07 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/456-third-party-notices/spec.md`

## Summary

Make the installer and the portable ZIP licence-correct for everything the default build ships:
add the missing licence texts to `doc/license/` (both packages take every `doc/license/*.txt`
through the one list of feature 441), generate a Code Viewer notice file from the pinned upstream
packages (verbatim licence and copyright blocks for the 236 shipped grammars and themes, the
Oniguruma / vscode-oniguruma notices of the WebAssembly engine, Shiki's MIT notice), rewrite
`doc/third_party.txt` so that it names every shipped third-party part, refers only to shipped
files and drops or marks what is not shipped, and add a build check that keeps it so. The WTL /
MS-PL compatibility question goes to the maintainer as a `decision` item.

Maintainer decisions followed (item `## Decisions`): **Scope** - binding: the whole notice and
every licence obligation of a binary distribution, not only the three texts; entries for parts
no longer shipped corrected or removed. The second decision (close after a full re-check and a
review) is a procedure decision; the run's steps and SC-001 / SC-002 (both packages built and
inspected) cover it.

## Technical Context

**Language/Version**: Python 3 (tools, checks, generator), Inno Setup 7 script (unchanged), plain
text (the notices)
**Primary Dependencies**: the pinned npm packages of `tools/codeview/pins.json` (`tm-grammars`
1.32.8, `tm-themes` 1.12.9, `@shikijs/*` 4.4.3) plus `vscode-oniguruma` 1.7.0 for its notices -
only for the generator, never for the build
**Storage**: files in the repository (`doc/license/*.txt`, `doc/third_party.txt`,
`tools/codeview/manual-licence-texts.json`)
**Testing**: `tools/test_check_third_party_notices.py` (unit tests and negative controls), the
build (`build.cmd` runs the new check and the 441 check), both packages built and inspected, the
441 installer probe for the installed set
**Target Platform**: the Windows packages (installer, portable ZIP)
**Project Type**: desktop application - packaging and documentation only, no product code
**Performance Goals**: the check runs in under 2 s in `build.cmd`
**Constraints**: the build stays offline (constitution I); the generator is the only step that
reads the npm registry and it runs only when the pins change; nothing in the product changes
**Scale/Scope**: 9 new licence files, about 650 KB of Code Viewer notices, one rewritten notice

## Constitution Check

| Principle | Gate | Result |
|---|---|---|
| I Build reproducibility | the build needs no network; generated files are committed | PASS - the generator is a maintainer tool, its output is committed, the check is offline |
| II Backward compatibility | no setting, file or behaviour of the program changes | PASS - only files under `doc\` are added; the installer script is unchanged (its wildcard takes them) |
| III Incremental modernization | small, verifiable steps | PASS |
| IV Windows commitment | - | N/A |
| V Plugin architecture | no plug-in ABI change | PASS - no code change |
| VI UI consistency | no UI change | N/A |
| Release documentation | CHANGELOG entry under `[Unreleased]`; `PRIVACY.md` stays true | PASS - *Installing and uninstalling* names `LICENSE.txt` and the `doc` folder generally |

Re-check after design: unchanged (no gate moved).

## Project Structure

### Documentation (this feature)

```text
specs/456-third-party-notices/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md, tasks.md
├── contracts/third-party-notices.md   # what the notice and its check guarantee
├── fix-log.md, closing-report.md
└── evidence/                          # audit outputs, package listings
```

### Source Code (repository root)

```text
doc/third_party.txt                         # rewritten
doc/license/license_apache2.txt             # new (SPDX Apache-2.0)
doc/license/license_mpl2.txt                # new (SPDX MPL-2.0)
doc/license/license_infozip.txt             # new (SPDX Info-ZIP)
doc/license/license_ms-pl.txt               # new (SPDX MS-PL)
doc/license/webview2_license.txt            # new (copy of src/common/dep/webview2/LICENSE.txt)
doc/license/md4c_license.txt                # new (copy of src/common/dep/md4c/LICENSE.md)
doc/license/libssh2_license.txt             # new (copy of src/common/dep/libssh2/COPYING)
doc/license/bzip2_license.txt               # new (copy of src/common/dep/bzip2/LICENSE)
doc/license/codeview_third_party.txt        # new, generated
tools/codeview/build_notices.py             # new generator
tools/codeview/manual-licence-texts.json    # new: the 9 TextMate-permissive texts, fetched once
tools/codeview/pins.json                    # + "notice_npm": vscode-oniguruma 1.7.0
tools/codeview/README.md                    # regeneration step
tools/check_third_party_notices.py          # new build check
tools/test_check_third_party_notices.py     # new tests
build.cmd                                   # runs the new check
```

**Structure Decision**: the licence texts live where both packages already take them
(`doc/license/*.txt`, feature 441), so neither the installer script nor `licence_files()`
changes and the 441 check keeps the two packages equal.

## Complexity Tracking

No violation.
