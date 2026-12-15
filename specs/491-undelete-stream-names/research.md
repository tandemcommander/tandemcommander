# Research - 491 Undelete stream names

## R1 Which names escape, measured

- Decision: refuse empty, `\`, `/`, `:` (first: also only dots and spaces, after feature 477's one-name
  rule - changed by review 1, see below).
- Rationale: measured at 8ce80b3f (`probe/result_before.txt`): `\..\..\x` and `/../../x` were written two
  folders up from the cache copy (F3) and from the restore target (Copy); `:$DATA` names the file's own
  unnamed stream (a false overwrite question, the other stream lost). NTFS itself never stores a stream
  name with `\`, `/` or `:`, so a real volume never loses a stream to the rule. Review 1: a name only of
  dots and spaces is NOT trimmed - the core's `SafeFileCreate` opens `SalPathToWExtAlloc`'s extended-length
  form (only whole `.` / `..` components collapse, nothing is trimmed), the plug-in's other opens use
  `SplU8ToWExtAlloc`; the measurement before restored the `.. ` stream as a stream of the file without a
  box, and NTFS stores `...`, ` `, `. .` - refusing them lost real streams.
- Alternatives: open the stream with the `\\?\` prefix (no normalization) - rejected: the core's
  `SafeFileCreate` decides the prefix, and `:` / dots stay harmful; sanitizing the name (replace `\`
  by `_`) - rejected: writes a stream under a name that never existed; the item asks to skip.

## R2 Where to decide

- Decision: while `CopyFile` collects the streams (before the base file is created), one decision per
  stream; the EFS raw enumeration filters by the same rule.
- Rationale: a *Cancel* then leaves nothing half written for that file, the "last stream sets the times"
  logic sees only kept streams, and the base-file-first order stays.
- Alternatives: decide inside the write loop - rejected: `continue` there skips the time set when the
  last stream is refused, and *Cancel* would need to delete a half-written file.

## R3 How to report

- Decision: the core's `DialogError(hErrParent, BUTTONS_SKIPCANCEL, "<source>:<stream>", IDS_BADSTREAMNAME)`
  with a per-operation *Skip all* flag reset where `SkipAllLongPaths` is reset (start of Copy / Move) and
  at the start of F3.
- Rationale: the same box and the same flag pattern `AppendPath` uses for a target path that does not fit
  (feature 115). One crafted image may hold thousands of such streams: *Skip all* or *Cancel* ends the boxes.
- Alternatives: `String<char>::Error` (OK only) - rejected (no way out of a box per stream); refuse the
  whole file - rejected: loses the file's own data, which is fine.

## R4 String id

- Decision: `IDS_BADSTREAMNAME` = 106, the next free id in the string bundle 96..111 (ids 96..105 used);
  rule 084: a free slot of an existing bundle.
