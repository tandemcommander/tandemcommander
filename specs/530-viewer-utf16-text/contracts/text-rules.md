# Contract: text rules shared by the viewer, Find Files and the DB Viewer

1. The encoding of a content is decided only by `SalTextDetect`; nobody tests for marks on their own.
2. A character is a code point: a pair is never split; a broken sequence is U+FFFD and always moves forward.
3. "Same letter" without *Case sensitive* is `SalTextFold(a) == SalTextFold(b)`; ASCII letters equal only ASCII letters.
4. "Whole word": no `SalTextIsWordChar` directly before or after.
5. Expression syntax = the present engine: `^ $ . [ ] [^ ] ( ) | * + ? \x`, at most 9 groups, the same error codes.
6. Headers are self-contained (Windows headers only), no globals that need initialization by the caller; safe to use
   from several threads with one object per thread.
