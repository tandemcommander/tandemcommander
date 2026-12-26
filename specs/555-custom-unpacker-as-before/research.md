# Research - 555

## R1 Where a command without a target runs

- **Decision**: in the target, unchanged, as at 731b3b2a9.
- **Rejected: the temporary folder of 554 with the command rewritten.** Built and measured first (109 of 116 probe rows, the rest faults of the probe): `../` before the
  bare name, `..\` for cmd.exe, `-o"$(TargetPath)"` for 7-Zip, a folder name of 2 characters, moving what an error left. A second reader found 22 cases; the ones that
  hold have one cause, the temporary folder: the command's other relative names (a list file, a script, `..`), programs that look at the existing files (only newer,
  skip, rename), detached programs, paths 3 characters longer, a name in the archive equal to that of the folder. Text rules cannot be right for every shell and script language.
- **Rejected: the full path instead of the name**: GNU tar reads `C:` as a computer, an unquoted name breaks on a space, WSL does not know it. **A hard link**: no exFAT, no
  OneDrive, no volumes, gzip refuses it.
- **Consequence**: the program the user added decides about existing files again, as in 0.7.0.

## R2 Which files the program wrote

- **Decision**: `ReadDirectoryChangesW` on the target folder with its subfolders (names, size, last write, creation), read on a thread of its own from before the start. A file of
  our own, made and deleted after the end, is the last change to wait for: the changes come in order. Exact at any depth, also for a file replaced by one of the same size
  with old times; the cost follows what was unpacked.
- When changes are lost (a full buffer) or not reported: a search of the folder for files whose change time lies between the start and the end. Archivers set creation and
  last write times to old values, not the change time. Both ends are read from a file made in the folder: a server has its own clock.
- **Rejected: a snapshot of the folder before and after**: twice the whole tree, with an archive in the root of a disk the whole disk.
- A new folder is searched by the change time as a whole (a program may unpack aside and rename); links are not followed; the archive is known by its file number.
