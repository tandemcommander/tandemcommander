# Contract - the start-up language choice (feature 472)

Header-only `src/common/salslgpick.h`, covered by saltests (`slg472_tests.inc`).

## SalSlgPickIndex

```cpp
int SalSlgPickIndex(const WORD* ids, int count, int englishIndex, WORD uiLang, BOOL exactOnly);
```

- `ids[i]`: the language identifier of installed module `i`; `englishIndex`: index of
  `english.slg` or -1.
- Returns the first `i` with `ids[i] == uiLang`; else the first with the same primary language
  (`ids[i] & 0x3FF == uiLang & 0x3FF`); else, when `exactOnly` is FALSE, `englishIndex` if >= 0,
  else 0; else -1. `count <= 0` or `ids == NULL` → -1.
- `CLanguageSelectorDialog::GetPreferredLanguageIndex` keeps its own name match first and then
  returns this function's result (its behaviour is unchanged).

## SalSlgParseProbeLangId

```cpp
BOOL SalSlgParseProbeLangId(const char* text, WORD* langId);
```

- 1 to 4 hexadecimal digits (no prefix, no sign, no spaces), value not 0 → TRUE and `*langId`;
  anything else → FALSE, `*langId` untouched.

## The seam (Debug builds only)

- Environment variable `TC_PROBE_UI_LANGUAGE`; when `SalSlgParseProbeLangId` accepts it, it
  replaces `GetUserDefaultUILanguage()` in `GetPreferredLanguageIndex`. Release builds contain no
  read of it (`#ifdef _DEBUG`).

## Start-up (WinMainBody)

- `Configuration.SLGName` empty (after the early read, or after the "not found" box) and at least
  one module installed → `GetPreferredLanguageIndex(NULL, FALSE)`; the selector is not opened.
- No module installed → the existing error and exit (unchanged).
