# Implementation Plan: The installer and the portable edition under the GPL version 3 or later

**Branch**: `571-packages-gpl3` | **Date**: 2027-01-01 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `/specs/571-packages-gpl3/spec.md`

## Summary

`LICENSE.txt` of both packages is taken from `doc/license/license_gpl3.txt` instead of the repository's `LICENSE`, and every
text that states the licence of the program or its packages says version 3 or later. Decisions followed: the whole package
changes, not only one plug-in; our source files and `LICENSE` stay version 2 or later; it is done before OpenSSL is used; the
Visual C++ runtime DLLs stay.

## Technical Context

**Language/Version**: resource scripts (rc), Inno Setup script, Python 3 tools, Markdown / text
**Primary Dependencies**: none new
**Storage**: N/A
**Testing**: `tools/check_licence_files.py` and its negative controls, `check_third_party_notices.py`, `sbom.py check`, `test_translate_fit.py`, `tools/release/test_release.py`, `translate.slt --verify`, full build, a hidden-desktop picture of About
**Target Platform**: Windows 11
**Project Type**: desktop application, its packaging and documents
**Constraints**: no source licence line and no published record changes; texts fit in 12 languages; no DeepL needed (the translations exist, only the number changes)
**Scale/Scope**: about 20 files and 22 translation files

## Constitution Check

- I Build reproducibility: unchanged; one more check in an existing build step. Pass.
- II Backward compatibility: no setting, format or interface changes. Pass.
- IV Windows platform: the sentence about GPLv2 is what this feature amends, on the maintainer's decision of 2027-01-01. Pass.
- V Plug-in architecture: the interface is unchanged; a note for plug-in authors is added to the documentation. Pass.
- VI UI consistency: two texts change by one character. Pass.
- Governance: an amendment with a rationale and a new version, 4.1.0 -> 4.2.0 (existing guidance materially changed, no principle redefined).

Re-check after the design: the same.

## Design

1. **Packages**: `setup/tandemcommander.iss` `[Files]` and `licence_files()` of `tools/portable/make_portable_zip.py` both name
   `doc/license/license_gpl3.txt` for `LICENSE.txt`. `tools/check_licence_files.py` compares them already; it also checks now that
   `LICENSE.txt` is the version 3 text and that both GPL texts are in `doc\license`.
2. **Texts**: the places of the item's table and every further hit of the search (research.md, *Places*).
3. **Translations**: the English of two entries changes; the existing translations with the new number are pinned in
   `translations/ui-overrides.json` and the merge writes them (stop-rules 2.13).
4. **Probes of 441 and 447** that compare the installed `LICENSE.txt` with the repository's `LICENSE` compare it with the version 3 text.
5. **Rules for later work**: constitution 4.2.0, `architecture/04-dependencies.md`, a note in `architecture/06-plugin-architecture.md`,
   one line in `CLAUDE.md`.

## Project Structure

```text
specs/571-packages-gpl3/   spec, plan, research (table of parts), quickstart, tasks, fix-log, closing-report, probe/
setup/  tools/portable/  tools/check_licence_files.py  tools/winget/templates/  tools/sbom/  tools/release/  tools/codeview/
src/lang/lang.rc  src/plugins/gitclient/lang/lang.rc2  src/plugins/codeview/web/licence-manifest.json
translations/  doc/third_party.txt  README.md  CHANGELOG.md  .specify/memory/constitution.md  architecture/
```

`data-model.md` and `contracts/` are left out: there is no data and no interface.

## Complexity Tracking

None.
