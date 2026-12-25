# Implementation Plan: The language list shows every language by its own name

**Branch**: `551-native-language-names` | **Date**: 2026-12-25 | **Spec**: [spec.md](spec.md)

## Summary

`CLanguage::GetLanguageName` - the one source of the name for the list and for the configuration page - asks Windows for the language's own name and makes its first
letter a capital by the rules of that language. The list gives the first column the room the longest name needs.

Maintainer decision followed: the native name (`LOCALE_SNATIVEDISPLAYNAME`), first letter upper case, in the language list and on the Regional page.

## Technical Context

**Language/Version**: C++20 (MSVC v143), WinAPI only; no new dependency, nothing stored, no new text
**Testing**: `saltests` (`lang551_tests.inc`), `probe/names551.ps1` on the hidden desktop with portable copies, before and after
**Scale/Scope**: `src/common/sallangname.h` (new), `src/salamdr2.cpp`, `src/dialogs2.cpp`, tests

## Constitution Check

I build: no new input. II compatibility: nothing stored or read differently. III: pure rule in `src/common/` with tests. IV: Windows API of Vista and later.
V: plug-in interface unchanged. VI: the same window in both themes. All PASS, also after the design.

## Structure

- `src/common/sallangname.h`: `SalUpperFirstLetterW`, `SalGetNativeLanguageNameW`
- `src/salamdr2.cpp`: `CLanguage::GetLanguageName`; callers `dialogs2.cpp` (`LoadListView`), `dialogs4.cpp` (`CCfgPageRegional::LoadControls`, unchanged)
- `src/dialogs2.cpp`: widths of the columns in one function, called after each filling
