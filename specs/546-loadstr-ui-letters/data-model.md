# Data model - 546

`text-places.tsv`: one line per place that loaded a text through the code page at 9c86ff311.

| Column | Meaning |
|---|---|
| module | `core`, `shared` or the plug-in |
| file, line | at 9c86ff311 |
| receiver | the function or statement the text goes to |
| judgement | `utf8`, `utf16`, `gone` (the statement no longer exists), `kept` |
| reason | for `kept`: why |

No stored value changes its form.
