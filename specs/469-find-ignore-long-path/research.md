# Research - 469 long paths in Find's ignore list

## R1 Display of a path longer than the list's buffer
- Decision: copy into the owner's `EDTLB_DISPINFO::Buffer` (MAX_PATH bytes) whole when it fits, else
  as many whole letters as fit (`SalU8TrimIncompleteTail` after a byte copy), display only.
- Rationale: the buffer is a member of `CEditListBox` shared by ~10 owners (feature 027 calls it a
  fixed ABI of the list); Find options already does this since 121/468.
- Alternatives: a heap buffer in `CEditListBox` (touches every owner and the edit's 468 limits -
  larger than the item); an ellipsis mark (rejected in Clarifications: conservative).

## R2 The in-place edit of a long item
- Decision (final, review 2): the edit of an item shown cut opens empty (`EDTLB_DISPINFO::Cut`,
  `CEditListBox::OnBeginEdit`); an empty edit is not saved, a typed text replaces the item whole; a
  text that does not fit is refused by the list since 468.
- Superseded: keeping the path for an edit handed back equal to the cut display
  (`SalElbEditKeepsStored`, review 1 M1: a changed cut text was stored cut) and refusing the edit with
  a message (review 2 S1: no rename of a long Find options name).
- Rationale: the item's Expected ("refuses or keeps the whole path").

## R3 Loading a long stored path
- Decision: `GetSize` (UTF-8 bytes incl. the terminator, `SalRegQueryValueExW8`) then a heap buffer of
  that size + 1 and `GetValue`; no upper limit.
- Rationale: measured - `GetValue` into 260 bytes returned ERROR_MORE_DATA (234): an error box at the
  start, an empty item, saved empty at the exit. The tree-state loader (mainwnd2.cpp) uses the same
  `GetSize` + heap pattern.
- Alternatives: a SAL_MAX_PATH_UTF8 buffer (still a limit; a path is never cut).

## R4 Prepare for the search
- Decision: a heap buffer `strlen(path) + 3` (leading and trailing backslash + NUL); no refusal.
- Rationale: by reading, a path of 2*MAX_PATH+ bytes made `Prepare` return FALSE and the search ran
  without any ignore item.

## R5 Other edit list owners (enumerated, `strcpy|lstrcpyn(dispInfo->Buffer`)
- User menu (`dialogs4.cpp`, `ItemName` loaded into MAX_PATH, edited <= 259 bytes), packer / unpacker
  titles and extensions (`dialogsp.cpp`, short fixed texts), masks of Highlighting / Viewers / Editors
  (`lstrcpyn MAX_PATH`, values loaded into MAX_PATH bytes), `dialogse.cpp` (not built), archiver
  auto-configuration (`packac.cpp`, its own Inbox item from 468): no source can hand them more than
  the buffer through these routes - not changed (noted in fix-log).
