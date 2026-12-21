# Implementation Plan: Translated menus keep a caption per popup; string bundles need no re-key

**Branch**: `517-menu-popup-captions` | **Date**: 2026-12-21 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/517-menu-popup-captions/spec.md`

## Summary

The translation merge (`tools/translate`) keys every menu popup by the shared id 0, so the last
popup's caption overwrote all others in 66 committed menus (6 menus x 11 language folders) and in the
shipped language modules. The fix gives each popup its own identity (anchor = first command id after
it, + rank among popups with that anchor), identifies string-table rows by their id alone (so a removed
bundle needs no re-key; provenance is read through the legacy row's own sidecar key), restores the
captions from `3945ecf7` with a one-off data script (which also migrates every `.origin` popup key),
lets the merge translate the few popups whose original was untranslated English (enabled languages
only), and adds a check - in the merge, stand-alone, and in the language-module build - that fails
when a translated menu repeats a caption whose English differs.

Maintainer decisions followed: the item is implemented whole as one feature, never split (binding).
The "ten attempts / ten reviews" decision is a procedure decision (not followed as a decision; the batch
instructions apply the same counts).

## Technical Context

**Language/Version**: Python 3.11+ (tools/translate), PowerShell 5.1 (build_langs.ps1)
**Primary Dependencies**: none new; `tools/translate` package (slt, match, merge), translator.exe (template export)
**Storage**: committed `translations/<language>/<module>.slt` + `.origin` JSON sidecars
**Testing**: `python -m unittest tools/test_translate_match.py` (new); `python -m translate.slt --verify`; `build.cmd full`; probe exporting the built `.slg` modules
**Target Platform**: Windows 11, developer tooling + shipped `.slg` language modules
**Project Type**: build/translation tooling + translation data
**Performance Goals**: the build's menu check adds a template export (~2 s) and a check (< 2 s)
**Constraints**: offline and deterministic in the build (constitution I); no DeepL for disabled languages (039); formal register (`--formality prefer_more`)
**Scale/Scope**: 22 modules x 11 language folders; 6 menus with 2+ named popups

## Constitution Check

- I. Build reproducibility: the build's new check is offline (export + compare), deterministic. PASS
- II. Backward compatibility: no product behaviour or settings change; `.origin` is an internal tool file, migrated in the same change; the `.slt` format is unchanged. PASS
- III. Incremental modernization: small, contained changes to `match.py` / `merge.py`, a new module. PASS
- IV. Windows commitment: unchanged. PASS
- V. Plugin architecture: no plug-in ABI change; only plug-in language data. PASS
- VI. UI consistency: restores the translated menu names users expect. PASS

## Project Structure

### Documentation (this feature)

```text
specs/517-menu-popup-captions/
├── plan.md, research.md, data-model.md, quickstart.md
├── contracts/menucheck-cli.md
├── fix-log.md
└── probe/   restore_popup_captions.py, export_built_slg.ps1, dupkeys.py, results
```

### Source Code (repository root)

```text
tools/translate/match.py        popup and string identity, provenance via legacy key, redo-accelerators
tools/translate/merge.py        uses the new keys; menu check per section; exit 1 on a repeat
tools/translate/menucheck.py    NEW: the rule + CLI (committed .slt or an exported folder vs templates)
tools/translate/README.md       popup key, no re-key, menucheck
tools/test_translate_match.py   NEW: unit tests (fixtures), NEG_TOOLS negative control
src/vcxproj/build_langs.ps1     build mode: export fresh templates, run menucheck, fail on findings
translations/*/{salamand,filecomp,diskmap,ftp,zip}.slt + every *.origin (popup keys)
.claude/skills/tandem-backlog-implement/stop-rules.md  §2.13 step 2 popup key
CLAUDE.md                       rule 084 corrected (no re-key since 517)
```

**Structure Decision**: tooling stays in `tools/translate`; the one-off restore is a probe script of the feature.

## Complexity Tracking

None.
