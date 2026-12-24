# Implementation Plan: Chinese, Russian and Ukrainian switched on again

**Branch**: `549-chinese-russian-ukrainian-on` | **Date**: 2026-12-24 | **Spec**: [spec.md](spec.md)

## Summary

The three languages are completed by the project's merge tool (DeepL with the description of the place): the gaps, the older machine
texts and the texts whose English changed while the languages were off. The tool learns Chinese access keys (`文件(&F)`). Every text is then
read against its English by machine readers and the wrong ones are pinned; plural texts are written by hand. The program chooses the plural
form of 21, 22, 101... by the rule of Russian and Ukrainian. Every dialog of every module is measured in the three languages, buffers are
compared with the lengths of the texts, and the program with its 21 plug-ins is driven in each language under code pages 1250 and 1252.
Then the languages are switched on and the documents follow.

Maintainer decisions followed: the three languages are switched on, gaps by DeepL, program and 21 plug-ins gone through, findings fixed here;
what DeepL does not cover by Claude, codex and agy with the best one chosen; a language that does not pass stays off; one feature, not split.

## Technical Context

**Language/Version**: C++20 (MSVC v143), WinAPI only; Python 3 for the translation tools and measurements
**Primary Dependencies**: DeepL (offline tooling only, never the build)
**Storage**: `translations/<language>/<module>.slt` + `.origin`, pins in `translations/ui-overrides.json`
**Testing**: saltests (plural rule), Python tests of the tools, `probe/layout549.py` (all dialogs measured), the window probe of 546 with
the real languages on the hidden desktop and in Windows Sandbox (code pages 1250, 1252)
**Target Platform**: Windows 11+
**Constraints**: plug-in interface unchanged; the texts people wrote in the eight shipped languages keep their meaning (FR-014)
**Scale/Scope**: 3 languages x 22 modules, 8,839 texts each, 262 dialog templates

## Constitution Check

- I Build reproducibility: the committed `.slt` files are the only input of the build; no network. PASS
- II Backward compatibility: stored language names unchanged; `ExpandPluralString` keeps its signature and its answers for every other language. PASS
- III Incremental modernization: PASS
- IV Windows commitment: PASS
- V Plug-in architecture preservation: no change of the interface. PASS
- VI UI consistency: both themes, scalings and all windows gone through. PASS

After the design: the same.

## Project Structure

```text
translations/{chinesesimplified,russian,ukrainian}/   texts of 22 modules
translations/{languages.cfg,ui-overrides.json}        switched on, pins
tools/translate/                                      access keys of Chinese, tests
src/common/salplural.h, src/salamdr4.cpp              plural rule; src/saltests/ checks
src/, src/plugins/                                    buffers, fonts, layouts where a measurement finds a defect
setup/tandemcommander.iss                             languages of the installer
README.md, CLAUDE.md, architecture/, CHANGELOG.md     what ships
specs/549-chinese-russian-ukrainian-on/probe/         measurements
```

**Structure Decision**: existing places; one new header for the plural rule.
