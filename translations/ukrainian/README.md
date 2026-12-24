# Ukrainian translation

Shipped since feature 549, with Russian and Simplified Chinese (switched off by feature 039 until then).

Added by feature 038. **No human translator has contributed to this language**: the texts come from DeepL; feature 549 completed them,
had every text read twice against the English and corrected what was wrong (`specs/549-chinese-russian-ukrainian-on/closing-report.md`).

Registered in `../languages.cfg` as LANGID **1058** with `origin = machine`,
which makes the build set a non-empty `SLGIncomplete` in every Ukrainian `.slg`.
The product then tells the user this translation is not fully human-reviewed and
points them at where to help.

To (re)generate:

```bat
python -m translate.merge --language ukrainian
```

Corrections from a Ukrainian speaker are welcome and take precedence — editing
text in a `.slt` here is enough; the merge step never overwrites a human-marked
entry. Add or remove rows only via a template refresh, since `.slt` import is
positional (see `../../tools/translate/README.md`).
