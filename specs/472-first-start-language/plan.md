# Implementation Plan: First start without a matching language module starts in English, no blocking selector

**Branch**: `472-first-start-language` | **Date**: 2026-12-13 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/472-first-start-language/spec.md`

## Summary

At start-up, when the configuration names no language module (fresh or non-persistent profile, or
the remembered module is gone), `WinMainBody` (`src/salamdr1.cpp`) asked
`CLanguageSelectorDialog::GetPreferredLanguageIndex(NULL, TRUE)` for an exact or primary-language
match of the Windows UI language and, without one, opened the modal language selector whose
*Exit* ends the program. Now the start-up takes the same preference order without the refusal -
exact, primary language, English, first installed module - and never opens the selector. The rule
moves into a header-only pure function (`src/common/salslgpick.h`, saltests); a Debug-only seam
(`TC_PROBE_UI_LANGUAGE`) supplies another UI language for the hidden-desktop probe.

Maintainer decisions followed: none (the item has none). The machine default language (policy /
HKLM preference) is a deviation (stop-rules §2.14): it waits on the maintainer's policy-root decision
(`enterprise-decide-policy-root-and-semantics`) and becomes an Inbox item.

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: WinAPI only (`GetUserDefaultUILanguage`, `GetEnvironmentVariableA` in Debug)
**Storage**: unchanged - `Configuration\Language` under the configuration root, saved as before
**Testing**: `saltests` (pure rule), hidden-desktop probe `probe/firstlang_probe.ps1`
**Target Platform**: Windows 11+, x64; installed and portable editions
**Project Type**: desktop application (core `salamand`)
**Performance Goals**: no measurable start-up change (one list scan that already ran)
**Constraints**: no UI string / dialog / registry / plug-in interface change; Release builds must not read the seam
**Scale/Scope**: 3 source files + 1 new header + tests + probe + one manual paragraph

## Constitution Check

| Principle | Check |
|---|---|
| I. Build reproducibility | No new dependency; the header is in `src/common/`. PASS |
| II. Backward compatibility | A stored language is used as before; users of shipped languages get the same module; the language stays changeable on the Languages page. The removed behaviour is the blocking selector of a first start without a match - the defect the item names (its *Exit* ended the program); the choice it offered stays in the configuration. No registry or ABI change. The change is gated by the state of the configuration: it acts only when no language is stored (a fresh or non-persistent profile, or a stored module that is gone) - no existing configuration changes its behaviour. PASS (behaviour change is the item's fix, documented in CHANGELOG via the closing report) |
| III. Incremental modernization | Small change at one site; the rule extracted into a pure header. PASS |
| IV. Windows commitment | WinAPI only. PASS |
| V. Plug-in architecture | The plug-in alternative-language selector (`plugins1.cpp`) is untouched. PASS |
| VI. UI consistency | No new UI; the selector stays reachable from the configuration. PASS |

Post-design re-check: unchanged, PASS.

## Project Structure

### Documentation (this feature)

```text
specs/472-first-start-language/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md
├── contracts/start-language-choice.md
├── probe/firstlang_probe.ps1 (+ result_*.txt)
├── fix-log.md, closing-report.md
└── tasks.md
```

### Source Code (repository root)

```text
src/common/salslgpick.h          # new: SalSlgPickIndex, SalSlgParseProbeLangId (pure)
src/dialogs2.cpp                 # GetPreferredLanguageIndex delegates; UI language through the Debug seam
src/salamdr1.cpp                 # WinMainBody: no selector at start-up, automatic choice
src/saltests/slg472_tests.inc    # new: checks of salslgpick.h
src/saltests/saltests.cpp        # include + call
help/src/hh/salamand/configuration_reg.htm   # one sentence: what the first start chooses
```

**Structure Decision**: core only; the pure rule in `src/common/` per *Working method*.

## Complexity Tracking

None.
