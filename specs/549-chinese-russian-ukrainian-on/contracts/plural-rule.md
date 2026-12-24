# Contract: plural forms (`src/common/salplural.h`)

`SalPluralValue(value, threeForms, langId)`: the number the limits of a plural pattern are compared with.

| Language | Pattern has the limit 4 | value | result |
|---|---|---|---|
| Russian, Ukrainian | yes | 0-20 | value |
| | yes | above 20, last two digits 11-14 | 5 |
| | yes | above 20, last digit 0 | 5 |
| | yes | above 20, otherwise | last digit |
| | no | any | value |
| any other | any | any | value |

The interface service `ExpandPluralString` has the same signature; its answers change only in the rows above that change the value.
