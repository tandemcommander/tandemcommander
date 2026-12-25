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
