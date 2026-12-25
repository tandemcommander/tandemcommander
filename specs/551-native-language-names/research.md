# Research - 551

- **Decision**: `GetLocaleInfoW(LOCALE_SNATIVEDISPLAYNAME)`. **Rationale**: the maintainer's decision; Windows keeps the names, no table in the program.
  **Alternatives**: `LOCALE_SNATIVELANGUAGENAME` + country (gives `中文(简体) (中国)`), a table of our own or `.slg` metadata (unknown to modules of third parties).
- **Decision**: the first letter by `LCMapStringEx(<name of the locale>, LCMAP_UPPERCASE | LCMAP_LINGUISTIC_CASING)`. **Rationale**: the rule of the language itself
  (Turkish `i` gives `İ`); a letter without a capital stays. Only the first letter is mapped, never the rest. A surrogate pair is one letter.
  **Alternatives**: `CharUpperW` (user's locale), the CRT (the C locale).
- **Decision**: the first column is at least as wide as before and grows to the longest name (`LVSCW_AUTOSIZE`); the second takes the rest. **Rationale**: the Spanish
  name is 46 characters long. The *Refresh* button refills the list, so the widths are set again there. Whether both columns fit is measured by the probe.
- **Decision**: the pure part is a header in `src/common/` (`sallangname.h`) with `saltests` checks.
