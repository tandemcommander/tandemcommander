# Contract: plural forms (`src/common/salplural.h`)

`SalPluralByLastDigits(langId, text)`: TRUE when the program runs in Russian or Ukrainian and the text holds a letter outside ASCII (a plug-in
without a module of the language shows English texts: they keep the English rule).
`SalPluralValue(value, byLastDigits)`: the number the limits of a plural pattern are compared with.

| byLastDigits | value | result |
|---|---|---|
| no | any | value |
| yes | 0-20 | value |
| yes | above 20, last two digits 11-14 | 5 |
| yes | above 20, last digit 0 | 5 |
| yes | above 20, otherwise | last digit |

The interface service `ExpandPluralString` has the same signature; its answers change only where the table changes the value. A pattern with two
forms works too: "в %d выделенн{ом файле|1|ых файлах}" gives 21 the singular, as the languages do.

Limit for the texts: the form for 1 also stands for 21, 31, 101, ... So only the noun next to the number (and what agrees with it) may change its form; a word
that means "one" or "this one" must not. "Чужие изменения в этом файле" would be shown for 21 files. Such a sentence is written without a number
("Чужие изменения там будут потеряны").
