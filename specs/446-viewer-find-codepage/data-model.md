# Data model - 446

No stored data. In memory:

- `CFindSetDialog::Text` - the Find field's text, UTF-8 / WTF-8, at most 200 bytes (unchanged).
- Search bytes - computed per search by `SalViewerFindBytes(Text, len, ContentEncoding, CP_ACP, ...)`:
  - `ContentEncoding == VCE_LEGACY` and the ANSI code page is not 65001: the text in the ANSI code
    page (round trip exact) or a refusal;
  - otherwise: the UTF-8 bytes unchanged.
  - Hex mode: `ConvertHexToString` as before (not through the rule).
- `SearchData` (plain) / `RegExp` (regular expression) get the search bytes right before the search.
