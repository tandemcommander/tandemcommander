# Tasks: Plug-in hot keys on F-keys run; F-keys never run letter bindings

**Input**: Design documents from `specs/444-plugin-fkey-hotkeys/`
**Prerequisites**: plan.md, spec.md, research.md, data-model.md, contracts/plugin-hotkey-lookup.md, quickstart.md
**Tests**: requested by the item (*Expected*: a `saltests` check; the probe `hk444_probe`).

## Phase 1: Setup

- [X] T001 Record the measurement before (probe 6 PASS / 3 FAIL at 268bad36) in specs/444-plugin-fkey-hotkeys/fix-log.md and keep specs/444-plugin-fkey-hotkeys/probe/result_before.txt

## Phase 2: Foundational (the pure rule, serves US1 and US2)

- [X] T002 Create src/common/salpluginhotkey.h with `SalPluginHotKeyFromKeyDown(WPARAM vk, BOOL ctrl, BOOL shift, BOOL alt, BOOL extended)` per contracts/plugin-hotkey-lookup.md (UTF-8 BOM, SPDX header, English comments)
- [X] T003 Add `TestPluginHotKey444` to src/saltests/saltests.cpp (include the header; F1..F12 and F24 keep their codes, never equal to the letters P..[; letters A..Z and digits unchanged; keypad 0x60..0x6F unchanged; OEM 0xBA..0xE2 unchanged; modifiers and the extended flag; 0 and > 0xFF give 0) and call it from main

## Phase 3: User Story 1 - an F-key binding runs (P1)

**Independent test**: probe row S2 F6-RUNS.

- [X] T004 [US1] Replace the `UpperCase[]` line of `CPlugins::QueryHotKey` in src/plugins2.cpp by `SalPluginHotKeyFromKeyDown` (include `salpluginhotkey.h`); a 0 result returns FALSE

## Phase 4: User Story 2 - F-keys and keypad keys never run letter bindings (P1)

**Independent test**: probe rows S1 F6-NOT-U and S3 NUM1-NOT-A; controls U-RUNS, A-RUNS.

- [X] T005 [US2] Update the comments that describe the old lookup ("QueryHotKey looks F6 up as U") in src/common/salrenamekey.h, src/keyboard.cpp (`IsSalHotKeyKeptAtLoad`) and src/fileswn0.cpp (before the Shift+F6 check): since 444 a kept Shift+F6 binding runs before the panel's Rename in Place

## Phase 5: Polish & verification

- [X] T006 `python tools/check_encoding.py --strict` -> TOTAL: 0 finding(s)
- [X] T007 `.\build.cmd` -> BUILD SUCCEEDED; saltests.exe -> 0 failed
- [X] T008 Run the probe (quickstart.md step 3) -> 9 / 0, registry restored identical; save specs/444-plugin-fkey-hotkeys/probe/result_after.txt
- [X] T009 Negative control: the saltests checks of T003 fail against the old rule (`UpperCase`-style mapping) - record in fix-log.md
- [X] T010 Record the person check (real keyboard: Ctrl+Alt+F6 binding in a panel and the command line) for the release checklist in fix-log.md
- [X] T011 CHANGELOG.md entry under `## [Unreleased]` naming that a Shift+F6 plug-in binding kept from before 346 now runs instead of Rename in Place (item *Notes*) - CHANGELOG.md has no `## [Unreleased]` section: the entry text goes into closing-report.md and to the maintainer (SKILL step 8.5)

## Dependencies

T001 -> T002 -> T003 -> T004 -> T005 -> T006..T010. US1 and US2 share T004 (one function); T005 is comments only.

## Parallel opportunities

T002/T003 (header and test) can be written together; T006 and T010 are independent.

## Implementation strategy

One small change: the rule (T002-T003), the call site (T004), the comments (T005), then the checks.
MVP = T002-T004.
