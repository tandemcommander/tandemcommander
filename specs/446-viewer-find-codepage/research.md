# Research - 446 viewer Find in code-page content

## R1 - Which code page are the viewer's buffer bytes in?

- Decision: the system ANSI code page (`CP_ACP`).
- Rationale: `CViewerWindow::CodeCharacters` (`src/viewer2.cpp`) converts the loaded bytes by the
  Coding menu's table into the code page the viewer draws in; legacy content is drawn by
  `MyTextOut` (ANSI) with a font of `UserCharset` (`GetDefaultViewerLogFont`, `src/viewer.cpp`);
  feature 398's seed decodes a legacy selection by `CP_ACP` (`viewer.cpp`, `SalFindSeedDecodeW`).
  Encoding the search text into `CP_ACP` is the exact inverse of that seed.
- Alternatives: compare through the reverse conversion table (the table already runs on the file's
  bytes before the search - the buffer is in the shown code page, so no reverse mapping is needed).

## R2 - Representability

- Decision: `WideCharToMultiByte(cp, WC_NO_BEST_FIT_CHARS, ..., &usedDefault)` and a round trip
  (`MultiByteToWideChar` back must give the same UTF-16); a code page that refuses the flag is
  retried without it and the round trip decides. Invalid UTF-8 / a WTF-8 lone surrogate fails the
  strict decode (`MB_ERR_INVALID_CHARS`) and is refused.
- Rationale: best fit maps `č` to `c` in 1252 - a search for another word.

## R3 - When to convert

- Decision: at each search (`CM_FINDNEXT` / `CM_FINDPREV` / `CM_FINDSET`), from `FindDialog.Text`
  and the current `ContentEncoding`.
- Rationale: `InitFindDialog` runs at viewer creation with the shared find state (432) before the
  file's encoding is detected; the Coding menu switches between UTF-8 and code pages.
  `SearchData` / `RegExp` are used only by `CM_FINDNEXT` (grep of `src/viewer*.cpp`).

## R4 - Case-insensitive search and whole words

- `LowerCase[]` = `CharLowerA` per byte (`src/common/str.cpp`), i.e. the ANSI code page: correct
  for the converted bytes (`É` C9 -> `é` E9 in 1250). Whole words use `IsCharAlpha` on a byte
  (ANSI) - correct for code-page bytes.

## R5 - The answer for a text the code page cannot hold

- Decision: a refusal message `IDS_VIEWERFIND_NOTINCP` (12358, free slot of the bundle 12352-12367
  that holds `IDS_FIND_NOMATCH`): "Cannot search for '%s': it holds characters that the code page
  this file is shown in cannot show." (UTF-8 template, `LoadStrU8`, as `IDS_FIND_NOMATCH`).
- Alternatives: "Cannot find the string" without searching - true for plain text, a guess for a
  regular expression with alternatives; one message for both is clearer.

## R6 - Regular expression error text

- `RegExp.GetPattern()` would hold code-page bytes after the fix; the message template is UTF-8
  (127), so the message shows `FindDialog.Text` (the typed pattern) instead.

## R7 - Review 1 (MUST 1): UTF-8 files shown as code-page content

- The viewer's detection (`ViewerDetectEncoding`) reads only the first 10,000 bytes; a UTF-8 file
  without a BOM whose start is ASCII is shown as code-page content. Before 446 its UTF-8 text was
  found (the UTF-8 bytes were searched). Decision: for code-page content the UTF-8 bytes are a
  second pass when the code-page form finds nothing, and the only pass when the code page cannot
  hold the text; R5's refusal without searching is replaced by the not-found message with the
  reason and the way out (Convert menu, UTF-8). Rationale: constitution II.
- Double-byte ANSI code pages and regular expressions: `regexp.cpp` parses bytes (META
  `^$.[()|?+*` and backslash); a converted pattern whose trail byte is syntax keeps its UTF-8 bytes.
