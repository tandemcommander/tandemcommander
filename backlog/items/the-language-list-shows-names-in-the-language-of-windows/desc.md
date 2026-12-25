---
title: The language list shows names in the language of Windows
type: bug
status: in-progress
severity: 3
area: panels-ui
source: manual
who: agent
created: 2026-12-25
updated: 2026-12-25
verified: 2026-12-25 4285cec6e
effort: S
feature: 551
related: []
depends-on: []
reason: -
---

# The language list shows names in the language of Windows

## Problem

The window *Select Language* and the *Regional* page of the configuration name the languages in the display language of Windows, whatever language the program runs in. With an English Tandem Commander on a Czech Windows the English window lists "Němčina (Německo)", "Francouzština (Francie)", ...; a Czech program on an English Windows lists "German (Germany)". Two languages are mixed in one window, and a user of a Windows whose language they do not read cannot recognise their own language in the very list that is there to choose it.

## Evidence

Seen by the maintainer on 2026-12-25 (Czech Windows 11, program in English: every row of the list in Czech).

By reading at 5b8701339:

- `src/salamdr2.cpp:3614` `CLanguage::GetLanguageName` asks Windows for `LOCALE_SLANGUAGE`, which is the name localized to the display language of Windows; nothing in `src` sets a UI language of the thread or process.
- Its callers: `src/dialogs2.cpp:916` (`CLanguageSelectorDialog::LoadListView`; the window is opened at the first start, from the configuration and for a plug-in without the chosen language - `salamdr1.cpp:4343`, `dialogs4.cpp:1110`, `plugins1.cpp:1932`) and `src/dialogs4.cpp:1051` (`CCfgPageRegional::LoadControls`).

Names .NET gives on the same machine (display / native): `nizozemština (Nizozemsko)` / `Nederlands (Nederland)`, `ruština (Rusko)` / `русский (Россия)`, `čínština (Čína)` / `中文（中国）`.

## Expected

Both places show every language by its own native name, the same on every Windows and in every language of the program, with an upper-case first letter: "Čeština (Česko)", "Deutsch (Deutschland)", "English (United States)", "Français (France)", "Русский (Россия)", "Українська (Україна)", "中文（中国）", ... All 11 shipped languages are readable (Cyrillic and Chinese without empty boxes) in Light and Dark and fit their place.

## Decisions

- Show each language by its own native name (`LOCALE_SNATIVEDISPLAYNAME`), first letter upper case, in the language list and on the Regional page - a user finds their own language whatever the language of Windows or of the program (2026-12-25)

## Approach

Change the one function `CLanguage::GetLanguageName`; measure what Windows returns for the language ids of all 11 `.slg` files first (some native names start with a lower-case letter; the casing must follow the language's own rule and leave Chinese alone). No new texts to translate.

## Notes

Not covered by the decision: the language names of the ZIP plug-in's self-extractor dialogs and of the PE Viewer also use `LOCALE_SLANGUAGE`; there they name the language of a package or of a resource, not a language to choose for the program.

## Log

- 2026-12-25 — created (source manual)
- 2026-12-25 — edited Problem
- 2026-12-25 — edited Evidence
- 2026-12-25 — edited Expected
- 2026-12-25 — edited Decisions
- 2026-12-25 — edited Approach
- 2026-12-25 — edited Notes
- 2026-12-25 — moved to Next position 1
- 2026-12-25 — verified at 4285cec6e: GetLocaleInfoW at 4285cec6e: LOCALE_SLANGUAGE gives Czech names for all 11 languages on a Czech Windows, LOCALE_SNATIVEDISPLAYNAME the native ones
- 2026-12-25 — run started, feature 551
