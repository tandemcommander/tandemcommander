# Research - feature 477

## R1 Where to refuse in the core

- Decision: at the start of the "add a new name" part of `CDiskCache::GetName` (after the lookup of
  an existing key, before `ContainTmpName`, which already probes the disk with the joined path) and
  again in `CCacheDirData::GetName` (the join itself).
- Rationale: `CDiskCache::GetName` is the single entry for every caller that adds a name
  (`AllocFileNameInCache`, `ViewFileInPluginViewer`, `MoveFileToCache`, the core's archive F3 / F4,
  the User Menu's batch file). A known key is answered from the existing entry (its tmp name was
  accepted when added), so refusing before the lookup would change nothing for valid names and is
  not needed.
- Alternatives: only in `AllocFileNameInCache` (leaves `ViewFileInPluginViewer` /
  `MoveFileToCache`, which have their own weaker check without `.`/`..`); rejected.

## R2 The rule

- Decision: refused = NULL, empty, contains `\`, `/` or `:`, or consists only of `.` and ` `.
- Rationale: these are exactly the names that make `<folder>\<name>` name something other than a
  file directly inside `<folder>`: a separator adds a component, `:` names a stream or (at the
  start) a drive, and Windows trims trailing dots and spaces from the last component, so `...` or
  `.. ` becomes the folder itself or `..`. Other invalid characters (`*?<>|"`, controls) are
  refused by the file system itself and cannot change the folder - not added (spec Clarification).
- Alternatives: reuse `SalIsValidFileNameComponent` (core-only, a different, broader rule with
  length semantics); a cleaning instead of a refusal (the item asks the core to refuse).

## R3 The SFTP name

- Decision: `SanitizeLocalName` (the download rule, CF-16 / feature 131), made non-static and
  declared in `operats.h`; buffer 512 bytes as the downloads (`SanitizeLocalName` refuses a name that does not fit:
  the existing "too long path" box, never a cut).
- Rationale: the item says "reuse `SanitizeLocalName`"; its output is always one component by R2
  (separators and `:` replaced, `.`/`..` and trailing dots/spaces disarmed, empty becomes `_`).

## R4 Callers of the error code

`AllocFileNameInCache` (zip.cpp) shows `IDS_VIEWFILEFAILED` (+ the "too long" line only for
`DCGNE_TOOLONGNAME`); `fileswn5.cpp` / `fileswn6.cpp` handle `DCGNE_TOOLONGNAME` specially and
every other code as the generic failure; the other callers pass `errorCode == NULL`. A new code is
therefore safe. `DCGNE_*` is not part of the plug-in interface (`src/cache.h` only).

## R5 Undelete

`undelete/fs2.cpp` passes `file.Name` read from the volume. NTFS and FAT names cannot hold `\`,
`/` or `:` in a well-formed volume; a crafted one is caught by the core refusal (R1). No change of
the plug-in.
