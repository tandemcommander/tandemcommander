# Fix log - 549 Chinese, Russian and Ukrainian switched on again

## Measured before (91f0775c1)

- `translations/languages.cfg`: the three languages `enabled = off`; `build.cmd full` makes 198 language modules (22 x 9 with English).
- `translate.merge --dry-run` against templates exported from that build: 1,369 texts without a translation in Chinese, 1,369 in Russian,
  1,394 in Ukrainian (57,214 / 57,214 / 57,597 characters).
- `probe/english_changed549.py 220cb72b8`: 126 English texts changed since the three languages were last refreshed; besides the name of the product
  29 with another meaning (string slots used again: 10285-10330, 13675, 14010-14100, ...): the old translation said something else. Set to
  `english_fallback` by `probe/mark_stale549.py`, so that they were translated again.
- The machine texts of Ukrainian were made without a description of their place: Host -> "Ведучий" (a host of a show), "selected director(y|ies)" ->
  "Режисер(и), обраний(і) для премії" (a film director). All machine texts of the three languages were translated again.
- Chinese access keys: 1,905 texts have the form `文本(&F)`, 72 had `&` before a Chinese letter - a key nobody can press.
- Plural texts: `ExpandPluralString` compares with limits, so "21 files" took the form of "5 and more" in Russian and Ukrainian (21 is singular there).

## Done

1. **Plural rule** (`src/common/salplural.h`, `src/salamdr4.cpp`, `contracts/plural-rule.md`): in a Russian or Ukrainian program a Cyrillic plural text
   chooses its form by the last digits (21 as 1, 22 as 2, 11-14 as 5). Checks: `src/saltests/plural549_tests.inc`.
2. **Chinese access keys** (`tools/translate/{validate,deepl,layout,merge}.py`, `contracts/chinese-access-keys.md`): the bracket form is made by the
   tools, repeated keys of a dialog get another letter. Tests: `tools/test_translate_accel_zh.py`.
3. **Merge**: DeepL with the description of the place, formal register. `--journal FILE` keeps every answer, so a broken run costs nothing twice (the
   first run of two languages at once ended with HTTP 429 and lost 21,600 characters); more retries.
4. **Plural texts by hand**: 133 pins (`probe/pins_plural.json`), DeepL cannot write the syntax.

## Findings fixed on the way

| Finding | Severity | Done |
|---|---|---|
| The tool that parts repeated access keys put `&` into a placeholder (`Отменить %&s`): the name was not shown, the text was. The eight shipped languages have none | 5 | `validate.key_spots`: no key in a placeholder, an escape, a variable or a plural form; Cyrillic texts get Cyrillic keys as people wrote them; tests |
| Buffers too small for Cyrillic: the notice of two equal-looking names (300 bytes besides the name, Russian needs 597), the encoding message of Code Viewer (256, needs 243 + number), the limit of the tree (300, needs 245) | 4 | larger (`fileswnb.cpp`, `codeview/viewer.cpp`, `fileswnt.cpp`); `probe/buffers549.py` compares 795 calls with the texts of all languages |
| FTP `IDS_PROXYERRUSERPASSAUTHUNSUP`: 370 bytes in Russian, 320 in Ukrainian for a buffer of 300 (cut at a whole letter; noted by 546) | 3 | shorter wording |
| Russian viewer menu showed the shortcuts of an older version (Ctrl+Space for Next coding, it is F8) | 4 | pinned |
| **The first start in Russian or Ukrainian ended with a crash** (0xC0000409): PictView joins its text about a damaged file in a buffer of 512 bytes with `_tcsncat` and a count one too large | - (this item) | `pictview.cpp`: 3,000 bytes and `_snprintf_s`; the same count in `exif/Translation.cpp` |
| Notices of the settings import (`cfgimpdlg.cpp`, 500 and 1,000 bytes) and the errors of an FTP operation (200 bytes) were cut in the two languages | 3 | 2,000 / 3,000 / 600 bytes |
| A pin of a text was used for a control with the same number: the *Close* button of an SFTP window was called "SFTP-клиент" | 5 | `merge.py` compares the English text; test in `tools/test_translate_match.py` |
| A person's Russian text said the opposite of the English one (the comment of `hide_main_dialog` in the settings of a self-extractor), and three dialogs used one access key twice | 3 | pinned |
| The bookmark organizer of the SFTP client: its title was the text of a menu with `&` and dots, its button the English word "Close" written in the source (all languages) | 3 | `sftp/dialogs.cpp`: `MenuTextToTitle()`, the button OK |
| `fit.py` gave the edges of controls the English dialog keeps outside its window (FTP *Advanced options*: 588-591) a place inside when the window got wider | 4 (this item) | they stay outside; test |
| A button drawn with an arrow (`CButton`: Find, Batch Rename, Convert, Pause, More) lost the first letters of its text: neither the merge nor the probe knew of the arrow | 4 (this item) | `fit.py` reads the calls in the sources and adds the room; `layout549.py` measures it; test |
| The result line of *Verify checksums* stands on the place of the label and the bar it replaces: a longer label pushed it aside and left it too little room (Russian, Ukrainian, French) | 3 (this item) | two controls on one place do not push each other; test |
| 4,700 of 6,100 Romanian texts were inherited without diacritics ("Calea sursa:") beside new ones that have them | 4 | `probe/diacritics549.py`: codex wrote the letters, an answer counts only when it is the same text without them; 3,971 rows and 35 pins corrected in place |
| The labels of the Shift keys in the bottom bar were English in Russian and Chinese | 2 | pinned |
| Texts written into a label at run time ("dummy" in the template) were not measured: the five names of the colours page, the two paths of an FTP operation, the result of *Verify checksums*, "Copy from current" of the FTP bookmarks were cut or ran over a neighbour (seen by the walks) | 3 (this item) | room in `src/lang/lang.rc` (410), `ftp` (750, 610), `checksum` (2000); `fit.py` keeps the width of a "dummy" label; test |
| The last line of a text of three lines was cut at its lower edge (page *Language*): the measure forgave a quarter of a line | 3 (this item) | the full height is asked for in `fit.py` and `layout549.py`; 6 more texts found and given room |
| The page *Language* promised that the choice also changes the "helps"; the product has none since 548 | 2 | the English text and its 11 translations |
| Texts of closed drop-down lists were cut (seen on the picture of the FTP page *Operations*: "Запитати корист..."): the measure knew no list, and the layout took width from them for the labels. 147 rows in the eleven languages did not fit, German and Czech among them | 4 (this item) | `probe/lists549.py` measures 63 lists of the program and its plug-ins in every language; room in the resources of FTP (settings pages 339 -> 399 units, 580), the core (205, 410, 2830), PictView (*Save as*), ZIP and Batch Rename; `fit.py` takes width from a closed list only when nothing else gives room, a quarter at most; `clip549.ps1` measures them in the live windows; test |
| Names the program understands only in English were translated by people years ago: the variables `$(ProxyHost)`, `$(Host)`, `$(Port)`, `$(FileName:20)` in the hints of Spanish, French and Romanian (who types `$(ProxyHuésped)` gets an error), the FTP commands USER, OPEN, HELP, SYST, MODE Z ("UTILISATEUR utilisateur@hôte:port") | 4 | 10 variables and 47 commands corrected by pins; `validate.py` refuses a translation whose variables differ; test in `tools/test_translate_match.py` |
| The joined name of two columns of an FTP server listing (30 bytes) was cut in Ukrainian | 2 (this item) | "Розш"; `buffers549.py` checks it |
| Spanish "<por defecto (ver (Configuración/..." with stray signs; the French name of the colour of an item under the mouse said "Favoris" (bookmarks) | 2 | pinned |
| Typing errors seen on the way: Romanian "Fișer", "Crează", "disk", "potirvește", "Confirm Suprascriere"; French "troisème", "erxemple", "d'Tandem Commander"; Hungarian "az Tandem Commander-hez"; German "Klicken sie" | 1 | corrected in place |

## Room for the texts (T012)

`probe/layout549.py` measures every compiled dialog (257 dialogs, 3,002 controls) at 96, 120, 144 and 192 DPI. Texts too long for their place, with
the layout the merge made before (width estimated from the number of letters):

| | before | with `tools/translate/fit.py` | with shorter texts |
|---|---|---|---|
| Russian | 404 | 53 | 0 |
| Ukrainian | 473 | 87 | 0 |
| Chinese (Tahoma + linked font) | 31 | 0 | 0 |
| Chinese in SimSun (a Chinese Windows) | 96 | 2 | 0 |

These numbers were measured with Microsoft Sans Serif. The live check (`clip549.ps1`, 52 findings in the first Ukrainian walk) showed that Windows
draws the dialogs with Tahoma ("MS Shell Dlg" + `DS_SHELLFONT`), which is wider: `fit.py` and `layout549.py` now measure both, and count the arrow of
a `CButton`. With that the three languages (Chinese also in SimSun) have 0 findings again. English itself had 5: room in `src/lang/lang.rc` and
`codeview/lang/lang.rc2`, two texts shorter ("(manual refresh may be needed)", "Files with longer lines open as plain text.").

### The eight languages that already shipped (T021, T022)

The first plan left them alone. The maintainer decided on 2026-12-24 that their texts belong to this item, too. A live walk through the Czech
windows with the layout of before confirmed the measure: 44 different texts were cut ("Domovská stránka:", "&Velikost (0 = výchozí):", ...).
`fit.py` now works for every language. The old geometry of the eight was exactly what the merge makes from the template (0 files differ), so no hand
work was lost.

| | before | measured layout | shorter texts too |
|---|---|---|---|
| Czech | 151 | 8 | 0 |
| German | 218 | 17 | 0 |
| French | 296 | 50 | 0 |
| Dutch | 190 | 11 | 0 |
| Hungarian | 94 | 3 | 0 |
| Romanian | 181 | 17 | 0 |
| Slovak | 182 | 14 | 0 |
| Spanish | 183 | 4 | 0 |

`probe/dialogs549.py` compares every dialog of these languages with the one of 91f0775c1 (257 dialogs, 3,002 controls each): 0 lost, 0 outside, 0 new
overlaps, 0 out of their row or order, 0 newly repeated access keys. It found one real defect on the way: in French and Russian the field of a size
jumped behind its unit ("KB [ ]") when its column moved; now what stands behind a field stays behind it. Tests: `tools/test_translate_fit.py` (18; without the
two rules of the walks exactly their two tests fail).

## The translations read by a second reader

Every machine text of the three languages was read by codex (`probe/review549.py`; the placeholders, escapes and access keys of an answer are checked
before it is taken), a sample of its corrections by Claude: Ukrainian 2,253 corrections, Russian 898, Chinese 882. The corrections had broken the
parting of access keys in 39 dialogs of Russian and Ukrainian; other keys were chosen, 0 dialogs repeat a key now. The 119 shortened texts of the eight
other languages were read, too: 13 corrections taken. `agy` was at its usage limit the whole day, so the third opinion of the item's decision was not
to be had (the decision says "where possible").

`probe/terms549.py` lists one English text with several translations (2,587 short texts; 130 differ in Russian, 116 in Ukrainian, 97 in Chinese). Nearly
all differ for a reason (a noun and a verb, a title and a button). Corrected: Ukrainian "Конвертувати" / "Перетворити" for one command, "бінарний" /
"двійковий", "KB" / "КБ"; Chinese "其它" / "其他", "改变驱动器" / "切换驱动器", and the FTP dialog that called *Retry* "详细" ("details").

## Walks through the windows

`probe/run549.ps1` starts a copy of the portable build with `lang/<language>.slg` only and goes through 239 windows of the program and its 21 plug-ins
(four processes at once), writes every text of every window, looks for "?" and boxes, and measures every control against its text (`clip549.ps1`).
`-Points 12` / `16` gives the dialogs of that copy the font of 150 % / 200 %. In such a copy message boxes, the windows *Git Client* makes in code
and the frame of the settings keep their size, so their CLIP lines (`#2477`, plug-in 8, `#2`) say nothing; at a real scaling Windows scales them.
CLIP lines of FTP 588, 590 and 782 are controls the program keeps outside the window. Windows' own dialogs and the *Cancel* of a property
sheet are in the language of Windows (Czech on this machine).

### The last walks (Release portable tree of 2026-12-24 10:11)

All eleven languages in the light theme, Russian, Ukrainian and Chinese in the dark one, Ukrainian at 150 % as well: 15 walks, 239 windows each. Czech, German and
French went through the dark theme with the build of 09:35. Cut texts found and corrected: the default proxy server in the FTP connection
options (Russian, Ukrainian, Spanish; `lists549.py` knows this list now), "Gefocuseerd en geselecteerd" on the Dutch colours page. The two paths of the
*overwrite* question are longer than their line and are shown with "..." by design.

Rows that say FAIL without a defect: PictView *broken picture* (the picture is taken before the message box is open, in 6 of 15 walks; the next row, taken
later, passes in all), and in Slovak every window with Windows' own *Cancel*: the machine's Windows is Czech, its "Zrušit" looks to the
probe like the Slovak "Zrušiť" without its last mark.

### Code pages 1252 and 1250 (Windows Sandbox, `probe/sbx549.ps1`)

An English Windows 11 whose system code page was set to 1252 and then to 1250, the portable Release tree, Russian, Ukrainian and Chinese. For each
language and code page 239 windows are looked for: 0 letters lost, no "?", no box in the pictures. One row failed (Chinese, 1252, PictView
*broken picture*: the picture was taken before the message box was open; the same row passes in the five other runs). `same546.py` between
the two code pages: about 9,580 texts per language, the only differences are the time of the last check for a new version, the free space of the drive and the
missing printer of the Sandbox. NOT DRIVEN there and on the host: the four plug-ins without a configuration window, folder history, PictView *page* /
*delete* / *copy to*, two dialogs of the Registry Editor, the last FTP window (they need a real keyboard).

## Review

### Round 1 (2026-12-24, reject: 3 MUST)

| # | Finding | What was done |
|---|---|---|
| 1 MUST (5) | Texts were cut at 125 % (1 to 8 a language, 8 in English): layout and probe measured 100, 150 and 200 % only (the layout also 125 %) | `fit.DPIS` and `layout549.py` measure every step of scaling Windows offers from 100 to 350 %: 100, 125, 150, 175, 200, 225, 250, 300, 350 % |
| 2 MUST (6) | At 175 % the letters are relatively 3.5 to 5.4 % wider than at 100 %: hundreds of cut labels a language (Russian 451, Ukrainian 520); 225 % less so | the same; the layout solved all but 75 texts, those got a shorter wording. English 10 -> 0: more room in seven dialogs, one shorter text (*Drives*). A page of the settings may be used up to one unit from its edge |
| 3 MUST (4) | With 21, 31, 101 five Russian and four Ukrainian sentences said "this file" | the second half of these sentences names no number; the limit stands in `contracts/plural-rule.md` |
| 4 SHOULD (4) | `translate.merge` / `relayout` did not say which texts do not fit | both print them with dialog, control, needed and present width; 0 now (test `test_what_does_not_fit_is_reported`) |
| 5 SHOULD (3) | Quotation marks around whole texts, set by the translation service | 16 of the review and 12 more (French, Spanish) corrected |
| 6 SHOULD (2) | "d'Tandem Commander" (French), "az Tandem Commander" (Hungarian), "feznêtre" | `rebrand.py` changes the word before the name (test `WordBeforeTheName`); 12 typing errors in French, Hungarian and Dutch corrected |
| 7 NOTE | the words about `.origin`, `quickstart.md`, the ROW of `dialogs549.py` | corrected |

Found on the way: the closed lists at the new scalings (14 texts) and three FTP, File Comparator and Registry Editor check boxes got room in their dialogs. The reviewer's own clean-up
ran `rm -rf /tmp/*.py`, which deleted the `.py` files directly in the maintainer's `%TEMP%` (see the closing report).
Measured after: `layout549.py` 0 for 11 languages, English and Chinese in SimSun at nine scalings; `lists549.py` 0; relayout "does not fit" 0; `buffers549.py` 0 over;
`dialogs549.py` nothing lost, outside, covered or out of order; `build.cmd full` and `build.cmd full release`: BUILD SUCCEEDED.

### Round 2 (2026-12-24, at dc7545787, reject: 1 MUST)

| # | Finding | What was done |
|---|---|---|
| M1 MUST (5) | A text the program writes into a control at run time was not measured: "Копирование" and "Перемещение" in the progress window, "защищено ..." under a password, the notes of the settings import were cut | `tools/translate/runtime_texts.tsv` names the controls and their texts (about 100 rows, `runtime_texts.py` explains the form); the layout and `layout549.py` measure them like the text of the resource, 189 texts a language. A test compares the table with the calls of the sources: a new `SetDlgItemText(..., IDC_X, LoadStr(IDS_Y))` without a row fails it |
| S1 SHOULD (4) | Texts named what does not exist any more: an official support forum in the Help menu, WinSCP, an e-mail address for reports | the command says "report an issue on GitHub", the others name the issues page (all eight older languages) |
| S2 SHOULD (3) | Stray quotation marks and brackets | corrected |
| S3 SHOULD (4) | Names of variables and key words were translated (12455-12458, `lower`, `upper`, `mixed`, `stripdia`, `target_dir`) | the names of the program are back |
| S4, S5 SHOULD (3) | Two words for hot paths in one language; line ends lost in the comments of the Hungarian self-extractor settings | one word a language; the line ends are back |
| N1-N4 NOTE | "every scaling" | the papers say: every step Windows offers from 100 to 350 % |

Negative control of M1: the new `layout549.py` on the tree of dc7545787 finds about 120 texts in ten languages, among them all of the reviewer's; on the tree now 0.
The table without the row of the *Pause* button: the test fails and names it.

Found on the way and corrected (the maintainer's decision: defects of texts of every shipped language, whatever the severity):

- **Spelling**: `probe/spell549.py` (public Hunspell dictionaries) and a search for words one letter away from a frequent one: about 830 texts of the eight older
  languages ("srveur", "Comfirnar", "beeindigd", "fișiercând", "Vereichnis"). Russian, Ukrainian and Chinese: none. Each correction of a short text was compared
  with the English one; that found two texts that said the opposite: the Spanish "at least 1 GB" for "at most 1 GB", and "Move Down" of the Dutch menu, which the first correction
  had made "Move Up".
- **English**: 13 misspelled words in 17 texts ("occured", "tranfers", "neccessary", "Advaced"); the pins that name a text by its English were renamed with them.
  Three controls of the FTP Client dialogs got more room.
- "Tandem Commander Project" as the name of the program (Dutch, French, Hungarian, Spanish), a German sentence in a Dutch text, an English one in a German text.

Measured after: `layout549.py` 0 for 11 languages, English and Chinese in SimSun; `lists549.py` 0; relayout "does not fit" 0; `buffers549.py` 789 calls, 0 over; `dialogs549.py` as
before; `test_translate_{fit,accel_zh,match}.py` OK; `build.cmd full` and `build.cmd full release`: BUILD SUCCEEDED, 264 modules, menu check 0.

### Round 3 (2026-12-24, at c868bcbdb, reject: 1 MUST)

| # | Finding | What was done |
|---|---|---|
| M1 MUST (4-5) | Texts the program puts together in a buffer first were not in the table, and fields of several lines were not measured: the flags of a file system in *Drive information* (up to 12 lines of 7), the advanced filter in *Find*, its settings and *Copy*, the encodings in the File Comparator, the address of a proxy server in the FTP Client | every call of the core and the plug-ins that writes into a control was read; 138 more texts are in `runtime_texts.tsv` (327 a language now), a value, a name or a path has a row that says so. `fit.py` and `layout549.py` measure a field of several lines by its height and a text with line ends line by line |
| S1 SHOULD (4) | 15 texts of eight languages named the address of a forum that does not exist | the address of the English text |
| N1 NOTE (2) | The test saw only a call that names the control and the string | a second test: each control a call names needs a row. `README.md` of the tools says what no test can see (a control named by a variable) |
| N2 NOTE (2) | French "tache", "Si n'y a pas" | corrected |

Negative control: the new `layout549.py` on the tree of c868bcbdb finds 6 to 20 texts a language and 5 in English; on the tree now 0. Taking one row out of
the table fails the test, which names the control.

What it took besides the new layout:

- *Drive information*: the field of the flags has nine lines (the window is 16 units higher); the Russian flags are shorter.
- The advanced filter: "Using Advanced Options: " in front of it is gone in every language, the text stands behind the button or label *Advanced* (`IDS_FFA_OPTIONS`
  removed). It was cut in English, too.
- Shorter texts: the Russian proxy address, two Ukrainian encodings.

Found on the way and corrected: four Dutch texts with "??" in the middle ("bestaan ??of"); the Ukrainian "Rename folder" sentence had the wrong case, "New file name" said
"new name of the file" (Ukrainian, French); *Undelete* did not shorten a long name in Ukrainian, whose names stand in angle quotation marks (`undelete/dialogs.cpp`).

Measured after: `layout549.py` 0 for 11 languages, English and Chinese in SimSun; `lists549.py` 0 of 693; relayout "does not fit" 0; `buffers549.py` 788 calls, 0 over;
`dialogs549.py` as before (its ROW: dialog 410 and the line and two buttons of *Drive information*, which moved down on purpose); `test_translate_fit.py` 27 tests OK; `saltests` 777,698
checks, 0 failed; `build.cmd full` and `build.cmd full release`: BUILD SUCCEEDED, 264 modules, menu check 0.

### Round 4 (2026-12-24, at b87382b8d, reject: 1 MUST)

| # | Finding | What was done |
|---|---|---|
| M1 MUST (4) | *Plugins manager*: the description of the selected plug-in was cut (it is a text of the plug-in's own language file, the table knew only texts of the same module) | `runtime_texts.tsv` takes `module:IDS_X`, the descriptions of all 21 plug-ins and the copyright line have rows. The field has two lines (the window is 8 units higher), the description of the Git client is shorter. A test asks for a row for every plug-in |
| S1-S3 SHOULD (3-4) | Texts of the opposite or of another meaning in Hungarian, German, French, Dutch, Spanish; informal address in some new texts; controls marked "a value" that show a text | corrected; then the whole set was searched: pairs of opposite words in all eleven languages (about 40 texts), informal address in German, French, Dutch, Spanish and Romanian (about 190 texts), each `-` row of the table compared with what the code writes |
| N1-N4 NOTE | Spaces around line ends, names of compressions, a value column that lost its alignment | corrected; `fit.py` moves the values of a column together |

Found on the way and corrected (the item asks for *all* texts in the language of the user):

- **Texts that were English in the code.** The Ukrainian walk showed "The image file is damaged or has an unknown structure." The sources of the shipped plug-ins and of the core
  were searched for sentences. PictView's Windows engine (`WicGetErrorText`) gives strings of the language file now, *Image properties* says "Unknown" instead of "No error." as the
  compression, and a printer that cannot be opened is said in the language of the user. The SFTP Client had its questions (overwrite, left temporary files), the reasons of its
  errors and the names of the status codes in English: 69 texts are in its language file. One each in the Code Viewer (*System code page*) and Undelete (the two filters of the
  file dialog). Translated by DeepL, read and corrected in all eleven languages (362 texts pinned): among others the reason in brackets stood in the middle of the
  sentence in five languages. 73 new texts in all.
- Russian *Undelete*: the check box "Always choose Yes" said "Always use cached data"; five more languages had it in the wrong form.
- French SFTP: "Impossible de télécharger" stood for both download and upload.

What stays English: the log of the SFTP and the FTP Client and what a server or a library says, the reports of PE Viewer and of an RPM file, the bug report, messages
that come before a language is loaded, and errors of the program itself (never shown in normal use).

Measured after: `layout549.py` 0 for 11 languages, English and Chinese in SimSun (356 run-time texts a language); `lists549.py` 0 of 693; relayout "does not fit" 0;
`buffers549.py` 793 calls, 0 over; `dialogs549.py` nothing lost, outside, covered or out of order (its ROW: dialog 410, *Drive information* and the lower part of the
*Plugins manager*, all moved on purpose); `test_translate_fit.py` 29 tests OK; the unit tests of the SFTP plug-in 280 passed; `saltests` 777,698 checks, 0 failed;
`build.cmd full` and `build.cmd full release`: BUILD SUCCEEDED, 264 modules, menu check 0.

All 15 walks repeated with this build (Release portable tree, all eleven languages, dark for the three new ones, Ukrainian at 150 %): exit 0; the findings are those of
the walk before (test paths shown with "...", message boxes at 150 %, the late *broken picture* in 4 of 15). *Plugins manager*, *Image properties* and the message about
a broken picture were looked at in the pictures.

### Round 5 (2026-12-24, at b6377ecee, reject: 2 MUST, both in texts)

| # | Finding | What was done |
|---|---|---|
| M1 MUST (6) | Hungarian FTP: "Átnevezi?" (rename it?) where *Yes* overwrites the file on the server; the same in the text of the option | "Felülírja?" in both. The reviewer read the questions of the other modules: no other harmful one |
| M2 MUST (4-5) | Plural texts: the ends of the words were left English or split ("5 director oare", "2 octetss", "2 directors tempora(l", "2 ausgewählte Verzeichnisse}"), 47 of them Romanian; nothing noticed | every plural text of all eleven languages was expanded for 1, 2 and 5 and read; about 110 corrected (Romanian all, with "de" from 20 on as its Git texts have it; French, Spanish, Dutch, German; also "Kopírovat 1 hodnota" in Czech and Slovak and three sentences in Chinese). `tools/translate/plural.py` makes the forms as the program does; `validate.check` refuses a text the program cannot read; a test compares the words the forms make with `plural_words.tsv`, the list that was read - on the texts of b6377ecee it reports 64 words and 3 texts that cannot be read |
| S1, S3-S9 SHOULD (3-4) | Texts of another meaning: German "konnte nicht gespeichert werden" for *open*, French "l'%s de la clé", Czech and Slovak "Sort by Path" = by extension, Dutch *active* for *inactive*, ... | all corrected |
| S2 SHOULD (4) | Informal address that the search of round 4 missed: it looked for pronouns, an imperative has none | the first word of every sentence whose English is an instruction was listed for six languages and read; about 45 texts corrected in German, French, Spanish, Hungarian and Romanian |
| NOTE | "Skip" for *Keep* in 7-Zip (Czech, Slovak), wrong words, typing errors, English texts of the bottom bar in French, Spanish and Romanian; the exit code of `dialogs549.py` | corrected; `dialogs549.py` knows the three dialogs that were changed on purpose and ends with 0 |

Found on the way: doubled words ("Wilt u echt wilt", "ha ha", "pentru pentru"), English words left in French, Spanish "?Desea", German "dass" for "das".

A second search of the same kind, by key words: for about 45 English words with one meaning (delete, copy, move, rename, source, target, empty, only, never, ...) every
translation was listed that has none of the usual words of its language for them; the same for English words left in a translation and for doubled spaces. All eleven
languages were read (about 2,300 rows; most are free translations and right). About 270 more texts of the eight older languages are corrected - "Suppression" for
*rewriting* (French), "niet gevonden" for *was found* (Dutch), "copiar" for *delete* and "Ordenar" for *Rename* (Spanish), "obsahom" for *attributes* (Slovak), English
"empty", "default", "custom" in Romanian - and five texts of Russian and Chinese (wording and spaces only).

Limit: Romanian says "101 de fișiere" (right: "101 fișiere"); the forms know limits, not the last two digits.

Measured after it: `build.cmd full` and `build.cmd full release` BUILD SUCCEEDED, 264 modules, menu check 0; `saltests` 777,698 checks, 0 failed; `layout549` {} for all
eleven languages, English and Chinese in SimSun; `lists549` 0 of 693; `buffers549` 0 over; `coverage549` and `check_encoding` 0; `test_translate_fit` 32 tests OK.
`dialogs549` found one new double access key (Romanian welcome window, "&Ieșire" beside "&Importă"): now "I&eșire", exit 0.

Walks after it (15, light and dark, `-Points 12`): exit 0, no new cut or lost text against round 4.

### Round 6 (2026-12-24, at 5b2c25057, reject: 5 MUST)

| # | Finding | What was done |
|---|---|---|
| M1 MUST (6) | Chinese: *CompuServe GIF* was missing in the list of formats of PictView's *Save As* - lost in this feature, no check saw it | restored; `validate.check` compares the parts and the patterns of a file filter, a test runs it over all texts. Negative control: the text of 5b2c25057 is refused |
| M2 MUST (6, also on `main`) | French: spaces inside the patterns of five file filters - `PathMatchSpec` finds no `a.jpg`, a saved JPEG gets the name `photo.jpg ` | the patterns of the English text; the same check. It also found `*exe` for `*.exe` in the English text |
| M3 MUST (4) | Russian and Ukrainian: access keys twice in menus the code builds from strings - `coverage549.py` reads only resources | `tools/translate/menukeys.py` reads the arrays `MENU_TEMPLATE_ITEM` of the sources (142 menus): 99 pairs, 26 of them in the eight older languages; all have a letter of their own, a test keeps it |
| M4 MUST (4) | Eight texts of another meaning: German "dekomprimieren" for *decrypt*, Dutch "van FTP server" for *to*, German, French, Hungarian "ignore the error" for *pass it to the application*, Czech, Slovak "Obnovit" for *Retry* | corrected |
| M5 MUST (4) | SFTP settings: *Resume* as a summary or a curriculum vitae in seven languages | corrected |
| SHOULD (3), NOTE (1-2) | about 150 single texts: wrong words, buttons that do not exist, typing errors | all corrected |
| NOTE | Names of keys translated as verbs, left English or different within one language | every key has one name in a language: 368 texts. "Ctr+" for "Ctrl+" in three English texts |

Found on the way: `translate.merge` moved access keys inside each bundle of 16 strings - neighbours by chance, no menu - and so undid a key set on purpose; it now
leaves strings alone and prints what `menukeys` finds.

Measured after it: both full builds BUILD SUCCEEDED, 264 modules; `saltests` 777,698 checks, 0 failed; `layout549` {} everywhere; `lists549`, `buffers549`,
`coverage549`, `check_encoding` 0; `test_translate_fit` 36 tests OK; `menukeys` 0 (before: 99); `dialogs549` exit 0 after one new double key (French copy
window, "A&vancé...").

### Round 7 (2026-12-24, at 712a5b714, reject: 3 MUST)

| # | Finding | What was done |
|---|---|---|
| M1 MUST (4) | `menukeys` read only the arrays `MENU_TEMPLATE_ITEM`; menus built by direct calls (Git Client, Code Viewer, Markdown Viewer, SFTP) still had keys twice, and the closing report said none has | it reads the calls that add an item, submenus, the windows of the Git Client page by page, own buttons and the check box of a message box (233 different menus and rows). Negative control: 138 pairs on the texts of 712a5b714, 45 of them in the eight older languages; now 0. About 110 texts got another key. Two message boxes whose buttons the code sets by hand have their texts in a comment array beside them |
| M2, M3 MUST (4) | About 25 labels of dialogs in the eight older languages said something else or the opposite; the dialog of *Undelete* with the state of a file | corrected |
| SHOULD, NOTE (1-3) | about 200 single texts of dialogs in the eight older languages; the Russian name of the Enter key; a tab character instead of `\t` in one text of eight languages | corrected |

Six of the longer texts did not fit any more (relayout reported them): shortened. Four dialogs had a key twice after the change: another key.
Added: two tests that read a small source (calls, submenus, `a ? x : y`, windows with pages, own buttons, a check box); 38 tests in all.

### The whole reading before review 8 (2026-12-24, after 22aaf966f)

The maintainer's decision of the day: what nobody has read in full is read whole and at once, for each kind of finding a check over all languages.

What no review had read in full: every kind of text (dialogs, menus, strings, questions) in every language - the rounds before read samples, key words or one kind.
So all of it was read: 33 readers, three a language, each every line of a third of the about 6,900 different texts of a language against the English; then one more
reader a language (11) judged each proposal refute-first, gave one name to one thing in the whole language and looked for the same defects in the other two thirds.

6,702 lines applied: severity 5: 22, 4: 164, 3: 1,248, 2: 2,455, 1: 2,813; none of 6. Chinese 215, Russian 122, Ukrainian 198, Czech 486, Slovak 484, Spanish 401,
Hungarian 574, French 691, German 892, Romanian 1,062, Dutch 1,577 (two thirds of it words written apart). The worst, all in the older languages:

| What | Where | Check for its kind |
|---|---|---|
| "Script must begin with "Connect to:"" with the keyword translated: a script written so is refused | FTP, several languages | `validate.check`: `Connect to:` and command-line options stay (`--wait` was `--attendez`, `--asteapta`); a test over all texts |
| A comment line of the settings file of a self-extracting archive without `;`: the overwrite setting and the icon index after it were lost | ZIP, German | `validate.check`: every line keeps its `;` |
| An address that is not the one the link opens (e-mail and web of PictView, the release page): `rebrand` rewrote it at each merge | all languages | `merge.py` keeps a text that is only an address; `validate.check` and the test |
| "case insensitive" as sensitive, "issued by" and "issued to" exchanged, "to archives" as "from archives", "may not" as "need not", the update of an archive "instead of" changes | FTP, Undelete, core | the reading itself |
| A sentence that sends the user to a command, page or button under a name it does not have | all languages | a script compared every quoted or named label with the label's own text (`Delete and Pack`, *Confirmations*, ...): 230 rows read, corrected |

Eleven English texts were wrong, too: "Ctr+C", "Pres Cancel", "Unable to found", "can been loaded", "want to lost", *File > Open as Text* (the command is *View Source*),
*Options > Viewers*, *Panel Archivers/Extensions*, 'Launch on Tandem Commander start', "Salamander Directory" twice, "About Salamander DiskMap Plugin".

On the way: a pin of `ui-overrides.json` that was not changed with the text brought about 200 old texts back at the merge; a script compared every corrected line with
the merged files (0 left) and all pins follow the texts now.

Checks after it (both full builds from this tree): BUILD SUCCEEDED twice, 264 language modules each; saltests 777,698 checks, 0 failed; no control too small in any language;
no buffer over; `dialogs549` 0 everywhere; `coverage549` exit 0; encoding guard TOTAL 0; the tests of the translation tools OK. Four texts of drop-down lists had become
wider than their lists (Dutch and French transfer mode, German file name format); shortened, `lists549` 0 of 693.

### The walks after the whole reading (2026-12-24, 17:12 to 17:32)

15 walks (`probe/run549.ps1`, Release portable tree of 5af805f37; three new languages light and dark, eight others light, Ukrainian also at 12 points): exit 0. Against the walks
before it no new cut and no lost letter; the rows that say FAIL are the known ones (PictView *broken picture* and the end of the Registry Editor: the probe's timing;
Slovak: buttons of Windows, in the language of Windows).
Ten pictures were looked at. In three of them (Slovak *Pack*, the Chinese settings) buttons were missing: the list of the windows has them, and the two walks run again alone show them - the
picture was taken before the window had painted itself whole.

### Round 8 (2026-12-24, at 5af805f37, **accept**: 0 MUST, 6 SHOULD, 9 NOTE)

It read the 7,319 rows changed since round 7 in all eleven languages. All 15 findings corrected, checked by the tests and measurements (maintainer's rule of the day: no new round):

| # | What | Correction |
|---|---|---|
| S1 (4) | German and Hungarian salamand 13880: *Ignore* "skips" the memory error instead of passing it to the program | corrected; the other nine languages read, right |
| S2 (3) | Dutch FTP 11240 "proxyserverdefinitief" - a wrong join of the reading | corrected; the reviewer read all 433 joined words, the only one |
| S3, S5, N3 (3, 2, 1) | Dutch FTP 10686, French File Comparator 1079, Hungarian FTP (5), Slovak FTP 10688, German PE Viewer 10118 name a label differently than the label | the label's own words |
| S4 (3) | Romanian Registry Editor, dialog 110: *Value Name* lost its access key | corrected; every text of all languages compared with the English: the only one. The test of the texts now fails for a dialog control without its key |
| S6, N4 - N9 | grammar and wording in Czech, Hungarian, Slovak, Chinese, German, Romanian | corrected |
| N1 (2) | The address check saw only a text that is nothing but an address, and `--wait` stood for a lost `-w` | whole words, addresses inside a sentence; tests; 0 texts affected |
| N2 | `@REVIEWS@`, `@INBOX@` in the closing report | filled |

After round 8: `build.cmd full` and `build.cmd full release` BUILD SUCCEEDED, 264 language modules, menu check 0; saltests 777,698 checks, 0 failed; no control too small in 11 languages, English
and SimSun; `lists549` 0 of 693, `buffers549` 0 over, `dialogs549` 0, `coverage549` exit 0; `translate.slt --verify` byte-exact (312 files, 103,242 entries); encoding guard TOTAL 0; tests OK.

## After the release: a gap between a field and its button (2026-12-26, reported by the maintainer)

*Copy* and *Move* in Czech showed 45 units between the path and the folder button (English: 5). Not feature 548 (Help buttons): `_Dialog.wider` of `fit.py` moved
the button with the right side of the wider window, but a field was made wider only when it reached to that side itself. Measured over all modules and languages: 155 pairs
(field, control right behind it) in 18 windows.

- Fix: `_Dialog.follow` - a field right before a control that moved gets the room (it never moves: its label and its column stand on its left), and so does what ends
  in one line with it, such as the subject above the path. Then `translate.relayout` for the 22 modules; before the fix the same pass changed nothing, so the difference is the fix alone.
- After: 87 windows of the eleven languages changed, no text changed, no new overlap, nothing outside a window, 1 pair left (Russian Checksum: 5 units, pushed by a longer label).
- Tests: six of `wider`, and `test_no_field_stands_far_from_its_button` over the shipped texts of all languages. With the code and the texts of 0.7.0 the tests that ask for a wider
  field and the one over the languages fail; those that say where a field must not grow pass either way.
- All 211 English windows made 40 units wider: 0 gaps, 0 new overlaps. In the program (`run549.ps1`, Czech dark, Ukrainian light) the pictures of the changed windows it opens are right.
- Independent review: accept, 0 MUST. Its findings (severity 1 to 3) are corrected: a list beside buttons of which the last stands in the low row grows too (six windows, none of them wrong
  in a shipped language); a field never grows out of its group box; a window that gets wider anyway takes one more step when a label would else break into two lines (Spanish File
  Comparator 130, German *Compare Directories* 191), never at the cost of a field.
