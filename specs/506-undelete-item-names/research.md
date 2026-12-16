# Research - 506 undelete item names

## R1 The rule

- Decision: `SalUndeleteItemNameUsableU8(name)` = `SalCacheTmpNameIsOneComponentU8(name)` (feature 477):
  refused NULL, "", any `\`, `/`, `:`, a name only of dots and spaces.
- Rationale: the item names it; one rule for "one name" in the program. A dots-and-spaces name is refused
  for an item although feature 491 keeps it for a stream: a stream always follows `<file>:` in the `\\?\`
  form, an item is a whole path component - `..` collapses to the parent (measured: a folder `..` wrote
  into the target's parent), and a restore also touches the path through routes outside the plug-in's
  `\\?\` calls (the core's `SafeFileCreate` reports `.. ` as error 123).
- Alternatives: the stream rule of 491 (accepts `..` - an escape); a wider rule refusing every character
  Windows forbids (the file system already refuses them, no escape; would change messages of today).

## R2 Box or rename

- Decision: the Skip / Skip all / Cancel box (`DialogError`, `BUTTONS_SKIPCANCEL`), text `IDS_BADITEMNAME`.
- Rationale: the conservative answer; the damaged-name dialog is the FAT first-character repair and its
  "All" prefix logic is built for one lost character.

## R3 Where the check runs

- Decision: in `CopyFile` (restore, not View) and `CopyDir`, on `filename` (the list's name, which keeps a
  refused name as read: `RenameDuplicateFiles` does not number it) before `FixDamagedName`, and on the name
  it returns. A skip adds the item's share of the total progress (file: size + 1, folder: `GetDirSize(r, 1)`).
- View (F3) unchanged: the core's cache refuses such a name (477), measured in 491's review.

## R4 Cancel inside a folder

- Measured: `CopyFileList` always returned TRUE, so a FALSE (Cancel) inside a folder ended only that
  folder's list. Decision: `CopyFileList` returns its result; `CopyDir` passes it up; the top level
  (`CopyOrMoveFromFS`) ignores it as before (it was always TRUE there: the change notification and the
  operation result stay as they were).
- Consequence checked: every FALSE of `CopyFile` / `CopyDir` is a Cancel or an error that ends the
  operation at the top level today; except the partial-recovery question's No, which means "not this
  file" - it returned FALSE and ended the rest of its folder. Decision: No skips only that file (its
  partial copy is still deleted).

## R5 A folder named ".." in the listing

- Measured: listing such a folder (beside the plug-in's own up-dir item) ends every Debug instance with
  "Detected memory leaks!" (NTFS, FAT, exFAT). The panel reserves ".." for the up-dir (spl_com.h, AddDir).
  Decision: `ListCurrentPath` leaves a folder named exactly ".." out (it is still reached by restoring its
  parent, where the box refuses it).
