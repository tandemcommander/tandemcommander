# Research - 488-rpm-cpio-bounds

## R1 What caps an RPM header?
- Decision: rpm's own limits (lib/header.c: `HEADER_TAGS_MAX` 0xFFFF entries, `HEADER_DATA_MAX` 0x0FFFFFFF bytes) and the bytes left in the file after the 16-byte preamble (index 16 bytes per entry + section).
- Rationale: the item asks for a cap by the file size; rpm's limits keep a multi-gigabyte file from asking for gigabytes, and rpm refuses headers beyond them, so no real package is refused.
- Alternatives: the file size alone (a 4 GB file could still allocate 4 GB); a fixed smaller cap (could refuse a large real header - rpm allows 256 MB of signatures).

## R2 What does the viewer show for a damaged entry?
- Decision: the entry's tag / type / offset / count lines, then `Data: damaged entry - its data lies outside the header section`; the rest of the dump unchanged.
- Rationale: nothing outside the section is read, the good entries stay visible; the dump's labels are English (untranslated), so no UI string.
- Alternatives: refuse the whole dump (hides the good entries); clip the entry to the section (shows partial data as if valid).

## R3 How is a refused header reported?
- Decision: `IDS_CPIOERR_HEADER` "Corrupted file header record." with the RPM title, before allocation; the viewer's existing follow-up box for a failed package stays.
- Rationale: an existing string - no translation refresh; the text names the defect.

## R4 I18N strings
- Decision: printed and bounded as a string array (rpm stores `RPM_I18NSTRING_TYPE` as count NUL-terminated strings, one per locale).
- Rationale: the viewer printed Count raw bytes (one byte for a one-locale summary) - a display defect found while measuring (severity 2), fixed here by rule 11.

## R5 cpio name size 0
- Decision: refused like a size above 10000 (`SalCpioNameSizeValid`: 1..10000); the name copied with `memcpy` of the known size (its last byte is checked to be NUL).
- Rationale: a stored name size counts the NUL, so 0 is never written by cpio; an empty name is size 1 (features 394 / 395 unchanged).

## R6 `.Z` decoder (TC-SEC-056)
- Decision: clear `MAXCODE(BITS)` entries of `PrefixTab` (the whole table) at start and on CLEAR; refuse `MaxBitsNumber < 9` (`INIT_BITS`) with `IDS_GZERR_BADFLAGS`.
- Rationale: the item; `compress -b` accepts only 9..16. Clearing more entries cannot change the decoding of a valid stream (entries past 256 are written before use).
