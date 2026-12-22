# Contract: text rules shared by the viewer, Find Files and the DB Viewer

1. The encoding of a content is decided only by `SalTextDetect`; nobody tests for marks on their own.
2. A character is a code point: a pair is never split; a broken sequence is U+FFFD and always moves forward.
3. "Same letter" without *Case sensitive* is `SalTextFold(a) == SalTextFold(b)`; ASCII letters equal only ASCII letters.
4. "Whole word": no `SalTextIsWordChar` directly before or after; the viewer and Find Files count `_` as a letter
   (`underscore`), the DB Viewer does not - as each of them did.
5. Expression syntax = the present engine: `^ $ . [ ] [^ ] ( ) | * + ? \x`, at most 9 groups, the same error codes.
6. Headers are self-contained (Windows headers only), no globals that need initialization by the caller; safe to use
   from several threads with one object per thread.
7. `saltextgrep.h` (Find Files): the caller gives pieces with their file offset and goes on at `*next`; the answer never
   depends on where the pieces end. The new regular-expression engine and UTF-16 inside other content are only tried where
   the old byte search cannot give the answer.
8. `saltextgrep.h`: content detected as UTF-16 is searched as UTF-16 and then as single bytes (ASCII, UTF-8), because a
   file may go on in them; a hit or a line of one byte (or none) beside a zero byte is a half of a UTF-16 character and does not
   count. The code page form is searched only in content that is not detected as Unicode.
