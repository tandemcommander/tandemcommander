# Research: DOS name variables

**R1. Where a stored command is read.** Only `CMainWindow::LoadConfig` (`src/mainwnd2.cpp`): own settings, a settings file (imported into the registry before
the start), Open Salamander / Altap (key read as the old configuration), the portable edition's hive. The user-started import (`cfgimport.cpp`) takes no
archivers. *Decision*: convert there, after the migration to 106 (it compares old default commands, among them ones with DOS variables).

**R2. Once.** `THIS_CONFIG_VERSION` 106 -> 107 would run `AutoInstallStdPluginsDir` (removed plug-ins come back) and reset the plugins.ver counters; and a
command written later by 0.7.0 on the same settings would stay. *Decision*: by content. The conversion is idempotent; when it changed something
the settings are saved right after the start, by the same `saveNewConfig` path a new version uses.

**R3. Quotation marks.** 7-Zip, RAR, `cmd` and `SalBatchInsideQuotes` toggle at every `"`. `\"` is an escape only for programs with the C runtime's rules. *Decision* (after review 1):
the reading of the program (`SalArchiverProgram`); a mark is never put behind a backslash or beside another mark; the state goes on from the program field to the arguments (the command is `<program> <arguments>`).

**R4. `$(TargetDOSPath)` when packing** is the path in the archive; custom packers pack into its root, so the value is `\` (*long file names* off) or empty.
`"\"` is an open quotation mark for the C runtime. *Decision*: `$(TargetPath)` without quotation marks.

**R5. Length.** `$(ArchiveDOSFullName)` (21) -> `"$(ArchiveFullName)"` (20): each replacement is one character shorter; the pair of marks for `cmd.exe` adds two. A result over the 261 units
the settings hold is refused. The function still refuses a buffer that is too small.

**R6. *Long file names* off.** Three limits of DOS programs hang on it: 128 bytes of the command line, 80 bytes of `folder\name`, and short names in the
list. A converted command has long names, so the first refuses ordinary folders. DOS programs do not run on 64-bit Windows. *Decision*: both limits go
(Windows' own command line limit and the 259 units of a path stay); the list keeps short names. Measured on the way: since feature 069 the list
gets the **full** short path (a relative name is made absolute before `GetShortPathNameW`) and the folder is counted twice, so
nearly every packing with the option off is refused. *Decision*: the short form of `folder\name`, its part below the folder.

**R7. The substitute name** (`PACKxxx.ext` beside the archive, renamed after the run) served only `ArchiveDOS*` of an archive that does not exist yet. *Decision*: removed.
`DOSArchiveFileName` (an archiver that recreates the archive under its short name) stays.

**R8. Texts.** Core: 8 (`IDS_EXECUTE_DOS*`); `IDS_FILEDATA_FILEDOSNAME` stays for the Information Line. Batch Rename and Registry Editor: 9 each. `IDS_PACKERR_UNABLETOREN` is also
used by `fileswn7.cpp`, `IDS_PACKERR_CMDLNLEN` by `PackCmdLineFits`.
