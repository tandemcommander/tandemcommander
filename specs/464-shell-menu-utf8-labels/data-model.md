# Data model - 464-shell-menu-utf8-labels

No stored data changes (configuration, registry, files). The in-memory forms that change:

## Menu item label (`CMenuItem::String`)

- Text of one item of the program's owner-drawn popup: optional access key (`&`), columns separated by `\t`
  (`ColumnL1`, `ColumnL2`, `ColumnR`).
- Encoding: mixed by origin - the program's strings (LoadStr, code page) and plug-in strings (UTF-8 by contract,
  052) as before; **items copied from a Windows menu (`LoadFromHandle`) are now UTF-8** (were the code-page
  form, cut under 65001). Drawing: strict UTF-8 first (feature 010); otherwise the display decoding of the
  code-page text (contract `display-decoding.md`), never an A GDI call.
- Length: as long as Windows gives it (the 2048-byte buffer is gone); allocation failure skips the menu as
  before (`LoadFromHandle` returns FALSE).

## Dark menu item of CodeView / MDView (`DarkItem`)

- `text`: `std::wstring` (was `std::string` of the code page), label + optional `\t` accelerator, read with
  `GetMenuItemInfoW` without a length limit.

## Code-page text drawn by the core

- Unchanged values; converted to UTF-16 at the drawing site with the display decoding.
