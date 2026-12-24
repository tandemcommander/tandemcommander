# Data model

- **Entry key** `<KIND>:<n>:<row>` as in `.origin` (`tools/translate/match.py`).
- **Origin** `human` | `machine` | `english_fallback` | `skip`. A pin is `human`.
- **Pin** `ui-overrides.json`: module -> language -> `SYMBOL` or `#<English>` -> text. A `_feature_549` list per module says why.
- **Languages** `languages.cfg`: `enabled = on` for all eleven.
