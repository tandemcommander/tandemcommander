# Research - 479 UnCAB unsafe names

## R1 Where to clean a member name

- **Decision**: in `CPluginInterfaceForArchiver::Notify`, right after `CabNameToU8` for `fdintCOPY_FILE` and
  `fdintPARTIAL_FILE`, into a buffer of `U8_MAX_CAB_ITEM` (= 2 x `U8_MAX_CAB_NAME`); the cleaned name is what
  `ListFile`, `DoThisFile`, `UnpackFile` and `ContinuedFileDialog` receive.
- **Rationale**: the listing and the operations must see one name - the panel's selection (cleaned names
  from the listing) is matched against the names FDI reports during extraction (`DoThisFile`); cleaning at
  the decode point makes both sides equal and makes `UnpackFile`'s join the safe name (the item's "again in
  `UnpackFile`" is satisfied: the name it appends is the cleaned one). Cleaning twice would be harmless
  (`SalArcCleanItemPath` is idempotent) but adds a second buffer for nothing.
- **Alternatives**: clean only in `ListFile` (the Unpack route Alt+F9 never lists - escape stays); clean only
  in `UnpackFile` (F5 selection names would not match the stored ones).

## R2 Growth of a cleaned name

`SalArcCleanItemPath` drops prefixes and `.` / `..` components and replaces characters 1:1; it grows only by
a `_` before a device-name component (>= 3 characters + separator -> at most 5/4). Twice the decoded
maximum always fits; `UnpackOneFile` (F3 of a listed name) and the display buffers use the same bound, so a
listed name is never refused for length after cleaning.

## R3 Next-cabinet name

- Measured at 1f4c7f56: `..\evil.cab` passes the existence check (`SalGetFileAttributes`, normalized), then
  `Open` fails with error 123 (the `\\?\` form keeps `..`), showing "Unable to create or open file" and
  "Cabinet not found." - the file is not read, but the user sees nonsense. A subfolder name (`sub\x.cab`) or
  `C:x.cab` would be opened.
- **Decision**: a plain file name = non-empty, no `\`, `/`, `:`, not only dots and spaces. Checked on the
  decoded name (code page -> UTF-8, what the plug-in joins and shows) and on the stored bytes when they are
  valid WTF-8 (what `Open` -> `CabPathToWExtAlloc` reads first): a DBCS trail byte 0x5C hides a separator in
  the code-page reading but not in the UTF-8 one. The disk name gets the same check when a next cabinet is
  named (the item's *Expected*; it is display only). An empty next-cabinet name = no next cabinet.
- **Where**: every `fdintCABINET_INFO` (the existing code checked only the first one of an `FDICopy`; a
  spanning file makes FDI open later cabinets inside one `FDICopy`), and `fdintNEXT_CABINET` before FDI opens
  `psz3 + psz1` itself.
- **Refusal**: `Error(IDS_UNSAFENEXTCAB)` then `-1` (FDI ends with `FDIERROR_USER_ABORT`, which `FDIError`
  keeps silent - the message is already shown). `SetLastError(0)` first: `Error()` appends the system text of
  the last error, which the decoding may have set (the measured box showed such an appended text).
- **Alternatives**: extract the current cabinet and stop the set there (more paths, a second message at
  `fdintNEXT_CABINET` for spanning files, unclear listing state) - rejected as less conservative.

## R4 Message text

`IDS_UNSAFENEXTCAB` = "The cabinet names its next volume with a path instead of a plain file name. The
cabinet was refused." - id 1044, the free slot of the bundle 1040-1055 (rule 084: no new bundle).
