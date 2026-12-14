# Research - 478 gz stored name escape

## R1 Where the stored gzip name enters

- Decision: clean it in `CDecompressFile::SetOldName` (fileio.cpp), after `ConvertNameToU8`.
- Rationale: `SetOldName` has one caller (`gunzip.cpp`) and is the only point a stored name
  enters; after decoding the name is UTF-8, where the byte `\` is never part of a letter (in a
  DBCS code page such as Shift-JIS it can be a trail byte - cutting before decoding would split a
  letter). `/` is already handled in the raw loop and can never be a DBCS trail byte (trail bytes
  start at 0x40).
- Alternatives: clean in `GetStreamHeader` (would leave `GetOldName` returning the raw name to any
  future caller); ignore the stored name always like `gzip -d` (changes every safe name the panel
  shows today - that is the open maintainer decision of the too-long item).

## R2 A stored name with no usable last component

- Decision: empty, `.` or `..` -> the stored name is dropped (`OldName = NULL`), `GetOldName`
  builds the archive's own name (existing code path for a .gz without a stored name).
- Rationale: measured today such a .gz cannot be unpacked at all ("This name has already been used
  for a directory"); the archive's name is a defined name, not a cut one.
- Alternatives: `_` (CleanOneName's empty-name answer) - a meaningless name.

## R3 Too-long flag

- Decision: unchanged. `tooLong` set by the reader means bytes of the final `/` part were dropped;
  the true last component is then unknown, so the refusal of feature 260 stays.

## R4 Member names

- Decision: after `SalTarNormalizeNameU8` (which already resolves `.`/`..`, unifies separators and
  drops a leading one), clean each `\`-separated component by the one-name rule, keep the
  separators including a trailing folder mark. Output grows by at most one byte per component (a
  `_` prefix for a device name); the caller allocates `2 * len + 2`.
- Rationale: the item's *Expected*; the 7zip plug-in (087) and ISO plug-in (327) already show
  cleaned names; listing, matching (`IsNamePresent`, `UnpackOneFile`) and extraction all read
  `header.Name`, so cleaning it once keeps them consistent.
- `SalArcCleanItemPath` (087) is not used: it drops the trailing separator (the folder mark the
  caller reads) and replaces an empty result by `_`; the normalized form needs neither.

## R5 Link names

- Decision: a link name that is normalized today (no `..`) is cleaned by the same function, so a
  link `b.txt -> c:x.txt` still names member `c_x.txt`. A link name with `..` stays unnormalized
  and reported (feature 309).

## R6 AgreeMask across a separator (item *Notes*)

- Not needed any more: the stored name is one component after the fix. The measured escape with
  mask `*.*` (Unpack) confirms the mask matched the separated name before.
