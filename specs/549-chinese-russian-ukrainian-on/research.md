# Research

## R1 What is translated again
- Decision: gaps + all machine texts (`--redo-machine`) + texts whose English changed since 220cb72b8 (`probe/english_changed549.py`: 126 differ,
  most only in the product's name, which the rebrand step handles; the rest is set to `english_fallback`).
- Rationale: 387,103 characters by the dry run, 476,202 left. The Ukrainian machine texts were made without a description of their place.
- Alternatives: only the gaps (leaves "talk-show host" and "director(s) nominated for the award" in the program); a second engine (not needed
  while the quota lasts).

## R2 Chinese access keys
- Decision: `(&X)` behind the text, before a closing colon, dots or the shortcut, the letter of the English text, another free letter on a clash.
- Rationale: 1,905 of 1,977 texts have it, all by people; the tool put `&` before a Chinese letter in 72, a key nobody can press.
- Alternatives: pins (hundreds).

## R3 Plural rule
- `ExpandPluralString` compares the number with limits (`{файлов|0|файл|1|файла|4|файлов}`): 21 gives the form of "5 and more".
- Decision: when the program's language is Russian or Ukrainian and the pattern has the limit 4 (three forms), numbers above 20 are reduced to their
  last digit (11-14 stay, 0 counts as "many"). The limit check leaves two-form patterns of an English-only plug-in alone.
- Alternatives: new syntax in the texts (the Translator's check and every plug-in text would have to follow).

## R4 Fonts
- Every font is made with `DEFAULT_CHARSET` or from the system's own (menu, status, caption); GDI and DirectWrite link a font with Chinese letters. To be
  verified on pictures (tasks).

## R5 Layout
- The merge widens controls into free space by an estimate. Decision: measure instead: every dialog of every built module is laid out in the font of the
  dialog (100, 150, 200 %) and each text compared with its rectangle; the eight shipped languages are the yardstick.
- Fixes in this order: shorter wording (pin), more room in the English template.

## R6 Installer
- Inno Setup 7 has Russian, Ukrainian and ChineseSimplified texts; version 6 lacks the Chinese ones: that entry is conditional.

## R7 Readers of the texts
- Decision: `agy` (batches, several at a time) reads text, English and place and answers with corrections; a correction is taken only after the checks of
  a machine translation and a second judgement by Claude. `codex` when it is not at its limit.
