# Research: 539

Measured on NTFS (Windows 11 26300) with folders carrying streams, see `fix-log.md`.

- **Decision**: a stream of the same name is found by opening `target:stream`; creating uses "create new". **Rationale**:
  the file system decides what the same name is (`OLD` and `old` are one stream, error 80). **Alternatives**: comparing the lists of names - would copy the
  file system's rule.
- **Decision**: all questions of a folder are asked before anything is written. **Rationale**: *Cancel* then leaves both folders untouched.
- **Decision**: *Skip* of a stream marks the "create folder" step of the script; the "delete folder" step of the same folder looks at the mark through
  the closing label that follows it (the way "copy folder time" finds it). **Rationale**: `RemoveDirectory` succeeds for a folder that has streams, so the
  source must not be tried. **Alternatives**: skipping the whole folder - "Skip All" given for a file would then leave out
  whole folders of new files.
- **Decision**: the read-only attribute of the target is cleared through a handle for the time of writing and set back. **Rationale**: a new
  stream on a read-only folder is refused (error 5), and customised folders are read-only; a handle follows a junction, the attribute calls do not.
- **Decision**: an agreed overwrite writes into the existing stream ("create always"). **Rationale**: as for files; works on
  hidden and system folders (measured). The source keeps its data until the whole folder is done.
- **Decision**: the silent overwrite of the Macintosh streams (`Afp_Resource`, `Afp_AfpInfo`) stays only for a folder just made. **Rationale**: there the
  file system made them itself; in an existing folder they are the user's data.
- **Decision**: a folder skipped at the FAT32 question no longer lets the program try to delete the folder around it. **Rationale**: the try ended with "the
  directory is not empty" and took the read-only attribute of that folder.
