# Closing report - 549-chinese-russian-ukrainian-on
Backlog item: chinese-russian-and-ukrainian-are-switched-on-again - Chinese, Russian and Ukrainian are complete, tested and switched on again
Outcome: closed

## What changed

- Simplified Chinese, Russian and Ukrainian are built, shipped and offered by the program and its installer: 11 languages, each with all texts of the
  program and its 21 plug-ins (7,730 texts a language).
- Texts of all eleven languages were measured in the fonts Windows draws them with; none is cut any more. The eight languages that already shipped had 94 to 296
  cut texts each (the maintainer's decision of 2026-12-24: corrected here, too). The dialogs are laid out by `tools/translate/fit.py`; some got more room.
- Russian and Ukrainian numbers take the right form of a word (21 файл, 22 файла, 25 файлов): `src/common/salplural.h`.
- Chinese access keys have the usual form `文本(&F)`.
- Buffers that were too small for Cyrillic texts are larger; one of them ended the first start in Russian or Ukrainian with a crash.
- `tools/translate/rebrand.py`: the word before the name follows it - "de Tandem Commander" (47 French texts said "d'Tandem Commander"), "a Tandem Commander"
  (68 Hungarian texts said "az").
- One English text is shorter: "(may need manual refresh)" on the *Drives* page.
- A text the program writes into a dialog while it runs has its room, too: `tools/translate/runtime_texts.tsv` names them, two tests find a new one.
- Romanian texts have their diacritics; about 830 texts of the eight older languages with typing errors are corrected, and 17 English ones.
- 73 texts that were English in the code are translated in all eleven languages: the questions and reasons of the SFTP Client, the errors of PictView,
  the filters of a file dialog of Undelete, one menu item of the Code Viewer.
- Every text of all eleven languages was read against the English by one reader and each correction judged by a second: about 7,700 texts corrected in all, most in the
  eight older languages - from the opposite meaning ("case insensitive" as sensitive) to words written apart; one thing has one name in a language.
- An address, a command-line option, a keyword and the `;` of a comment line stay as in English; a check refuses a text that changes them, or a dialog control that lost its access key.
- About 110 texts with plural forms were broken ("2 octetss", "5 director oare"). `translate.validate` refuses a text the program cannot read, and a test compares the
  words the forms make with a list that was read (`tools/translate/plural_words.tsv`).
- PictView's *Save As* and the file dialogs of Markdown Viewer, PictView and ZIP work in French again (spaces in the file patterns); a check compares the filters.
- An access key no longer stands twice in a menu, a window of the Git Client or a message box the code builds from strings (99 pairs in arrays, 138 more in
  calls; `tools/translate/menukeys.py`); a key of the keyboard has one name in a language.
- The Help menu of these languages says what the command does (report an issue on GitHub); it still named an official forum.

### Where the texts come from (7,730 a language)

| | people (inherited) | DeepL | codex | Claude | the better of Claude and codex | pins of earlier features |
|---|---|---|---|---|---|---|
| Russian | 5,054 | 1,155 | 1,263 | 249 | 7 | 2 |
| Ukrainian | 7 | 5,343 | 1,891 | 481 | 7 | 1 |
| Chinese | 5,349 | 1,443 | 853 | 77 | 6 | 2 |

Counted when the languages were complete; the reviews and the whole reading (Claude) corrected some hundred of these texts in each language later.
"codex" are DeepL's texts it corrected as a second reader and texts DeepL left in English. `agy` was at its usage limit the whole day, so two instead of three
opinions were compared (the decision says "where possible").

### CHANGELOG entry (no `[Unreleased]` section exists - for the maintainer to add)

- **Simplified Chinese, Russian and Ukrainian are back** (feature 549): the program, its 21 plug-ins and the installer are complete in these
  languages, 11 besides English in all. Numbers take the right form of a word in Russian and Ukrainian, Chinese menus have their access keys in the
  usual form.
- **Texts are no longer cut in translated windows** (feature 549): in Czech, German, French, Dutch, Hungarian, Romanian, Slovak and Spanish 94 to 296
  texts of dialogs, among them the values of drop-down lists, did not fit their place. All windows were measured and laid out again. Romanian has
  its diacritics. Every text of the eleven languages was read against the English and about 7,700 were corrected,
  among them questions and hints that said the opposite.

## Measurements (before / after)

| What | Before | After |
|---|---|---|
| texts without a translation: Chinese / Russian / Ukrainian | 1,369 / 1,369 / 1,394 | 0 / 0 / 0 |
| old translations of another meaning (string slots used again) | 29 | 0 |
| `probe/layout549.py`, texts that do not fit (257 dialogs, 3,002 controls; before: 100, 150 and 200 %, after: every step Windows offers from 100 to 350 %): Russian / Ukrainian / Chinese in SimSun | 404 / 473 / 96 | 0 |
| the same: cs / de / fr / nl / hu / ro / sk / es | 151 / 218 / 296 / 190 / 94 / 181 / 182 / 183 | 0 |
| English texts that do not fit at 125 % or 175 % | 10 | 0 |
| `probe/lists549.py`, texts of 63 closed lists, 11 languages | 147 found by its first, smaller version | 0 |
| names of the program translated in Spanish, French, Romanian, ... (variables / FTP commands) | 10 / 47 | 0 |
| texts the program writes at run time (356 a language) that do not fit, eleven languages together | about 120, with the texts put together in a buffer 145 more | 0 |
| `probe/buffers549.py`, 793 calls with a fixed buffer | 3 cut, 1 crash | 0 |
| `probe/dialogs549.py`, the eight languages against the start | - | 0 lost, outside, covered, out of order (its ROWs are dialogs 410, 550 and 2600, changed on purpose) |
| `probe/run549.ps1`, 239 windows of the program and 21 plug-ins, 11 languages, light and dark, 150 % | 52 cut texts in the first Ukrainian walk, 44 in Czech | 0 cut, 0 lost letters; the rows that say FAIL are explained in `fix-log.md` |
| `probe/sbx549.ps1`, the same windows, code pages 1252 and 1250, 3 languages | - | 0 lost letters, the same texts on both |

Commands: `quickstart.md`, `fix-log.md`.

## Checks

`build.cmd full` and `build.cmd full release`: BUILD SUCCEEDED, 264 language modules, version check OK, menu check 0. `translator.vcxproj` (Release, Win32) from
scratch: exit 0. `saltests`: 777,698 checks, 0 failed. `check_encoding.py --strict`: TOTAL: 0 finding(s). `check_path_buffers`, `check_help_ways`,
`check_probe_captures`: 0. `translate.slt --verify`: byte-exact. `test_translate_{fit,accel_zh,match}.py`: OK. The registry was restored after every walk.

## Reviews

Eight independent rounds; the last one accepted it without a MUST.

| Round | MUST | What it was | What was done besides correcting it |
|---|---|---|---|
| 1 | 3 | texts cut at 125 % and 175 % scaling, "this file" after 21 or 101 files | every step of scaling from 100 to 350 % is measured |
| 2 | 1 | texts written into controls at run time were not measured | `runtime_texts.tsv` and its tests |
| 3 | 1 | texts put together in a buffer and fields of several lines not measured | both are measured |
| 4 | 1 | texts that were English in the code | 73 texts moved to the language files |
| 5 | 2 | broken plural texts, a wrong question before overwriting | plural check, `plural_words.tsv` |
| 6 | 5 | a lost file format, spaces in file filters, access keys twice | filter check, `translate.menukeys` |
| 7 | 3 | access keys twice in menus built by calls, labels of another meaning | `menukeys` reads calls and windows; then every text of every language was read whole |
| 8 | 0 | 6 SHOULD, 9 NOTE: 26 texts, the address and option checks saw less than the papers said | all corrected; the checks look for whole words and for an address in a sentence, a dialog control that lost its access key fails the test |

## Maintainer decisions

The three languages are on; the gaps come from DeepL; the program and the 21 plug-ins were gone through and what was found is corrected here; what DeepL
does not cover was written by Claude and codex and the better text taken; no language had to stay off; one feature, never split: followed. The limits of ten
attempts and ten review rounds are a decision about the procedure; the maintainer lifted them on 2026-12-24 ("item 12 must be finished").

## Limits

- Romanian says "101 de fișiere" (right: "101 fișiere"): the plural forms know limits, not the last two digits.
- Message boxes' own buttons, *Cancel* of a property sheet and Windows' file dialogs are in the language of Windows.
- In every language English: the logs of the SFTP and the FTP Client, what a server or a library says, the reports of PE Viewer and of an RPM file.

## Owed to a person

- One line added to `manual-checks-owed-before-the-next-release`: access keys on a Russian / Ukrainian keyboard, a Chinese input method, a Chinese Windows (SimSun), a real
  scaling of 150 % / 200 %, the opinion of a native speaker.
- The CHANGELOG entry above.

- Look at `%TEMP%`: a reviewer of this run deleted the `*.py` files that lay directly in it (`rm -rf /tmp/*.py`, against the rules). By the names seen earlier that day these may be
  `e_common.py`, `ed.py`, `ed524.py`, `lib542.py` - working files of older runs.
- `D:\rev549b` (476 MB, the working copies of the second reviewer) was not removed, the permission guard refused the command. It can be deleted.

## Findings fixed on the way

The table of `fix-log.md` (severity 5 or less, and all defects of texts).

## New Inbox items

None.
