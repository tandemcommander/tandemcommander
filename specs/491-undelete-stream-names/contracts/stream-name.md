# Contract - Undelete stream names (feature 491, plug-in internal)

`src/common/salundeletedisk.h`:

```cpp
// TRUE when 'name' (a named NTFS stream's name read from the volume, UTF-8) can follow "<file>:" in a
// path and stay a stream of <file>: not NULL, not empty, no '\', '/' or ':'.
inline BOOL SalUndeleteStreamNameUsableU8(const char* name);
```

- Refused: NULL, `""`, any `\`, `/` or `:`. Accepted: every other name (bytes >= 0x80 included, a name
  only of `.` and ` ` included - review 1 of 491), up to the 765 bytes a stream name can hold.
- Applied by the Undelete plug-in to every named stream before `':' + name` is appended to a path:
  `CPluginFSInterface::CopyFile` (F3 into the disk cache, Copy / Move into a target, also inside folders),
  the EFS raw-data enumeration (`EFIC_CONTEXT::EncryptedFileImportCallback`), the _DEBUG-only
  `TestUndeleteOnExistingFile`.
- A refused stream in `CopyFile`: `DialogError(..., BUTTONS_SKIPCANCEL, "<source>:<name>",
  IDS_BADSTREAMNAME, NULL)` unless *Skip all* was chosen in this operation; Skip / Skip all leave the
  stream out, Cancel returns FALSE before anything of the file is written. No stream left: nothing is
  written; F3 fails (no viewer), a restore goes on.
- No change to the plug-in interface, the core or the configuration.
