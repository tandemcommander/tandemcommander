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
| The labels of the Shift keys in the bottom bar were English in Russian and Chinese | 2 | pinned |

## Room for the texts (T012)

`probe/layout549.py` measures every compiled dialog (257 dialogs, 3,002 controls) at 96, 120, 144 and 192 DPI. Texts too long for their place, with
the layout the merge made before (width estimated from the number of letters):

| | before | with `tools/translate/fit.py` | with shorter texts |
|---|---|---|---|
| Russian | 404 | 53 | 0 |
| Ukrainian | 473 | 87 | 0 |
| Chinese (Tahoma + linked font) | 31 | 0 | 0 |
| Chinese in SimSun (a Chinese Windows) | 96 | 2 | 0 |

`fit.py` works only for these three languages: the committed files of the other eight do not change. Tried on them it would lower their numbers as
well (Czech 386 -> 30, German 554 -> 57) - an item of its own. Tests: `tools/test_translate_fit.py`.
