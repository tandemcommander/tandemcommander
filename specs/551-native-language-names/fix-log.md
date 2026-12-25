# Fix log - 551-native-language-names

Backlog item `the-language-list-shows-names-in-the-language-of-windows`.

## Before (4285cec6e, Czech Windows 11)

`GetLocaleInfoW` for the ids of `translations/languages.cfg` and English (1033):

| id | `LOCALE_SLANGUAGE` (shown until now) | `LOCALE_SNATIVEDISPLAYNAME` |
|---|---|---|
| 1029 | Čeština (Česko) | čeština (Česko) |
| 1031 | Němčina (Německo) | Deutsch (Deutschland) |
| 1036 | Francouzština (Francie) | français (France) |
| 1043 | Holandština (Nizozemsko) | Nederlands (Nederland) |
| 1038 | Maďarština (Maďarsko) | magyar (Magyarország) |
| 1048 | Rumunština (Rumunsko) | română (România) |
| 1049 | Ruština (Rusko) | русский (Россия) |
| 1051 | Slovenština (Slovensko) | slovenčina (Slovensko) |
| 2052 | Čínština (zjednodušená, pevninská Čína) | 中文(中国) |
| 3082 | Španělština (Španělsko, mezinárodní řazení) | español (España, alfabetización internacional) |
| 1058 | Ukrajinština (Ukrajina) | українська (Україна) |
| 1033 | Angličtina (Spojené státy) | English (United States) |

Callers of `CLanguage::GetLanguageName`: `CLanguageSelectorDialog::LoadListView` (the list, also for a plug-in) and `CCfgPageRegional::LoadControls`. No other.

The dry run of `create-new-feature.sh` took over two minutes (three processes for each of 594 branches and 540 folders); the number was computed by one
pipeline over the same sources instead (highest 550), the branch itself was made by the script.

`probe/run551.ps1` on a portable build of 4285cec6e (`evidence/result_before.txt`): NAMES FAIL in an English and a Czech program (11 of 12 rows not in the
language's own name) and in the list for a plug-in (10 of 11); the other rows PASS.

## Change

- `src/common/sallangname.h` (new): the own name of a language and its first letter as a capital by the rules of that language; a name that does not fit is refused.
- `CLanguage::GetLanguageName` uses it; an unknown language is still `?`.
- The columns of the list are set after each filling (they were set only at the opening, not after *Refresh*); the first one grows to the longest name. The
  longest name now is the Spanish one: 220 pixels in a column of 236, so nothing moved at 100 %.

## After

| Check | Result |
|---|---|
| `run551.ps1`, 6 runs side by side (English, Czech, Russian, Chinese; Default and Dark; the list for ZIP without its Russian module), 21 s | 37 rows PASS, 0 FAIL (`evidence/result_after.txt`) |
| pictures (`evidence/*.png`) | looked at: Cyrillic and Chinese readable, nothing cut, nothing private |
| `saltests` | 778,877 checks, 0 failed (105 of them new) |
| `check_encoding.py --strict` | `TOTAL: 0 finding(s)` |
| `build.cmd full portable`, `build.cmd full` | `BUILD SUCCEEDED`, 264 language modules |
| `translator.vcxproj` (Release, Win32) rebuilt into an empty folder | exit 0 |

Attempts that were the probe's own faults: the first plug-in run had no `plugins.ver` in its copy, so ZIP was not installed there and no list opened.

No text, menu or dialog changed: no `.slt` refresh. NOT DRIVEN: a Windows in another display language (the unit tests ask in a thread whose preferred language is
English and then Czech); a display scaling other than the one of this machine.

The item's *Evidence* names the first start: since feature 472 the program picks the language there without this window, so nothing is to be tested.

## Findings fixed on the way

- Severity 2: the columns were set only when the window opened. Opened with 3 language modules and then *Refresh* with 9 or more, a vertical scroll bar came and the
  columns no longer fitted: a horizontal bar appeared and hid a row. Measured by the reviewer's own probe with 1, 3, 6, 7, 8, 9 and 12 modules: before the bar
  appears, after it does not, in Default and Dark (columns 246 + 149 without a vertical bar, 236 + 142 with one).

## Review

One independent refute-first review: 0 MUST, 0 SHOULD, 6 NOTE. It repeated the probe before and after with the same results and showed that the unit tests fail (22 of
105) when `LOCALE_SLANGUAGE` is put back. The longest own name of 394 Windows locales has 134 bytes, the buffers have 200. The notes: an outdated comment in
`src/dialogs4.cpp` (corrected), the first start, the finding above, the missing `saltests` row and the scaling (recorded here), the closing records (written).
