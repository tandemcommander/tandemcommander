# Closing report - 551-native-language-names
Backlog item: the-language-list-shows-names-in-the-language-of-windows - The language list shows names in the language of Windows
Outcome: closed

## What changed

The window *Select Language* (from the configuration and for a plug-in without the program's language) and the *Language* page of the configuration
show every language by the name it uses for itself, with a capital first letter by the rules of that language. The names come from Windows
(`LOCALE_SNATIVEDISPLAYNAME`), the program holds no table. The first column of the list takes the room the longest name needs, also after *Refresh*.

## Measurements (before / after, commands)

`powershell -File specs/551-native-language-names/probe/run551.ps1 -Exe <Debug_x64_portable> -Label <before|after> -Work <folder>`: before 11 of 12 rows not in the
language's own name (10 of 11 in the list for ZIP), after 0; results and pictures in `evidence/`.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `check_encoding.py --strict` `TOTAL: 0 finding(s)`; `build.cmd full` and `build.cmd full portable` SUCCEEDED; `saltests` 778,877 checks, 0 failed.
- `translator.vcxproj` Release|Win32 built into an empty folder.
- Probe: 37 rows PASS, 0 FAIL.

## Reviews (findings and what was done)

One independent review without a MUST or SHOULD; its six notes are corrected or recorded (`fix-log.md`, *Review*).

## Owed to a person (the lines added to the release checklist)

Nothing for the checklist; the CHANGELOG entry below has no `[Unreleased]` section to go to.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

1. A horizontal scroll bar appeared in the list after *Refresh* when language files had been added (severity 2): the columns are set after each filling now.

## New Inbox items (slug - title)

None.

## CHANGELOG entry (there is no `[Unreleased]` section; the maintainer adds it)

- **The language list named the languages in the language of Windows** (feature 551): on a Czech Windows the window *Select Language* showed "Němčina (Německo)" also
  in an English program. Every language is now written in itself - "Čeština (Česko)", "Deutsch (Deutschland)", "Русский (Россия)", "中文(中国)" - in the list, on the
  *Language* page of the configuration and in the list for a plug-in that lacks the program's language. *Refresh* with more language files no longer brings a
  horizontal scroll bar.
