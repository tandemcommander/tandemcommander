# Contract - the listed name of an NRG audio track (feature 499)

Header `src/common/salnrgcdtext.h` (header-only, pure, no globals):

- `bool SalNrgTextIsStrictUtf8(const unsigned char* s, size_t len)` - true when `s[0, len)` is strict
  UTF-8: no overlong form, no encoded surrogate (U+D800-U+DFFF), nothing above U+10FFFF, no cut
  sequence; ASCII (including control bytes) is UTF-8.
- `unsigned int SalNrgCdTextCodePoint(unsigned char c)` (review 1) - the code point of a byte of a
  non-UTF-8 title: windows-1252 for 0x80-0x9F (undefined bytes keep their C1 code point), else the
  byte's value (ISO 8859-1).
- `char* SalNrgLabelToU8Alloc(const char* label)` - the title in UTF-8 in a `malloc` buffer: a copy
  when strict UTF-8, else converted byte by byte with `SalNrgCdTextCodePoint`; NULL only when out of
  memory.
- `char* SalNrgAudioTrackListedNameAlloc(int number, const char* label)` - the listed name: UTF-8
  title (above), then `SalNrgAudioTrackNameAlloc(number, utf8)`, then `SalArcCleanItemName` in a buffer
  of strlen + 2 bytes; `malloc`, the caller frees; NULL only when out of memory or the name cannot be
  formatted.

Guarantees: the result is strict UTF-8; it is a safe single item name by feature 087's N3; a title
already safe ASCII gives exactly `SalNrgAudioTrackNameAlloc`'s result; nothing is cut (every
character of the title appears, replaced or not); idempotent cleaning.

Caller: `CAudio::ListDirectory` (src/plugins/uniso/audio.cpp); the panel listing's rule
(`SalListingAcceptsFileU8`, feature 329) decides afterwards, as before.
