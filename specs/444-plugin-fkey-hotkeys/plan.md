# Implementation Plan: Plug-in hot keys on F-keys run; F-keys never run letter bindings

**Branch**: `444-plugin-fkey-hotkeys` | **Date**: 2026-12-01 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/444-plugin-fkey-hotkeys/spec.md`

## Summary

`CPlugins::QueryHotKey` (`src/plugins2.cpp`) builds the hot key a key-down looks up from
`UpperCase[(BYTE)wParam]` - a character case table applied to a virtual-key code. Letter keys are
already 'A'..'Z'; the table changes only non-letter keys (F1..F11 -> P..Z, keypad 1..9 and
operators -> A..O, some OEM keys by code page), so F-key bindings never run and those keys run
letter bindings. The fix moves the hot-key construction into a pure header
`src/common/salpluginhotkey.h` (`SalPluginHotKeyFromKeyDown`) that keeps the key code as it is
(modifiers and the extended flag as before; code 0 or above 0xFF never matches), calls it from
`QueryHotKey`, and checks it in `saltests`. The probe `hk444_probe` drives the panel path.

Maintainer decisions followed: none (the item has none).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: WinAPI (`commctrl.h` `HOTKEYF_*`)
**Storage**: N/A - stored plug-in hot keys (registry `Plugins\<n>\Menu\<m>\HotKey`) unchanged
**Testing**: `saltests` (pure rule), hidden-desktop probe `specs/444-plugin-fkey-hotkeys/probe/hk444_probe.ps1`
**Target Platform**: Windows 11 x64
**Project Type**: desktop application (core `salamand.vcxproj`)
**Performance Goals**: N/A (one table lookup replaced by none)
**Constraints**: plug-in ABI unchanged; no UI text, no translation
**Scale/Scope**: one function in the core, one new header, comments in three files

## Constitution Check

| Principle | Check |
|---|---|
| I Build reproducibility | header-only, no new dependency - PASS |
| II Backward compatibility | stored bindings and the plug-in ABI unchanged. Behaviour changes only where the old one was a defect (a key running another key's binding, an accepted binding never running); one visible consequence - a Shift+F6 binding kept from before 346 now runs instead of Rename in Place - is the item's intended result and goes into the changelog - PASS |
| III Incremental modernization | one function changed, the rule extracted with tests - PASS |
| IV Windows | WinAPI only - PASS |
| V Plug-in architecture | no interface change - PASS |
| VI UI consistency | no UI change - PASS |

Post-design re-check: unchanged, PASS.

## Project Structure

### Documentation (this feature)

```text
specs/444-plugin-fkey-hotkeys/
├── plan.md, research.md, data-model.md, quickstart.md
├── contracts/plugin-hotkey-lookup.md
├── fix-log.md
├── probe/hk444_probe.ps1, result_before.txt, result_after.txt
└── tasks.md
```

### Source Code (repository root)

```text
src/common/salpluginhotkey.h     # new: SalPluginHotKeyFromKeyDown (pure)
src/plugins2.cpp                 # CPlugins::QueryHotKey uses it
src/saltests/saltests.cpp        # TestPluginHotKey444
src/common/salrenamekey.h        # comment: QueryHotKey no longer looks F6 up as U
src/keyboard.cpp                 # comment in IsSalHotKeyKeptAtLoad
src/fileswn0.cpp                 # comment before the Shift+F6 check
```

**Structure Decision**: the core project only; the header goes beside `salrenamekey.h` in
`src/common/` (header-only rules, CLAUDE.md).

## Complexity Tracking

None.
