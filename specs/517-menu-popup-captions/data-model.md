# Data model - 517

## Entry key (plan, output, `.origin`)

`(kind, section_number, slot)`, rendered in `.origin` as `<kind>:<section_number>:<slot>`.

| Row | slot |
|---|---|
| dialog caption | `#caption` |
| dialog control | control id |
| menu command | command id |
| menu popup (id 0) | `#popup:<anchor>:<rank>` (NEW; was `0`, shared) |
| string | string id (section_number = bundle ordinal, as before) |

## Identity (matching template to legacy)

Same as the entry key, except a string row: `("STRINGTABLE", None, id)` - the ordinal is ignored.

## Provenance lookup

`was = origin[legacy entry key]` (the key the legacy row had in its own file), so a renumbered bundle
keeps `machine` / `human` / `english_fallback`.

## `.origin` migration (one-off, this feature)

- `MENU:<n>:0` removed everywhere;
- a menu with one popup: its value moves to `MENU:<n>:#popup:<anchor>:0`;
- the 6 menus with 2+ popups: `human` (restored), the current value (last popup kept), or `english_fallback`.
