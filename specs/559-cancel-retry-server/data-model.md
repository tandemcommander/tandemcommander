# Data model: 559-cancel-retry-server

**List of the temporary folder** (`CSalZoneRemover`): folder number of the top; per file or link: name below the top, number, size, creation, last write and change time,
number of names; per folder: name, number. Made once; never extended.

**New target folders** (`CSalZoneMadeFolders`): path and number of each folder the program made, the upper one first. State: *waiting* → *removing* → *done*, or
*waiting* → *stopped*; *stopped* is final and is set by the next unpack.

**Scope of answering calls** (`CSalAnswering`): queue of calls, state *in use* → *given up* (final). A call: function, result, error, undo; state *running* → *done*, or
*running* → *left alone* (the helper undoes it when it returns).

**File to go on with** (`CSalReopen`): number, bytes needed.
