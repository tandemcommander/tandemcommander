# Research: 557-mark-without-freeze

Measured on the maintainer's machine (16 cores, NTFS, network = `\\localhost\C$`, Debug x64 of 618b2aaa3). Numbers of the
program: `fix-log.md`, probe `probe/mark557_probe.ps1`.

**After three reviews the design changed (`fix-log.md`, *Review 3*)**: no script is read, and there is one watch for a disk or share at its
root whose reports are kept only for the places. R1 and R5 below are as they were decided first; what replaced them is marked.

## R1. Can the files of the unpacker be told from those of other programs?

- **Decision**: no; a file that changed in a watched folder while the unpacker ran gets the mark and the wait window says so.
- **Rationale**: one exact way was found. A process started with a changed primary group of its token (the logon SID) puts that
  group on every file it makes; tar, 7-Zip, Git tar and bash, Python, cmd and even WSL were told apart without a mistake. It was
  turned down: the group has to be put back on every file, which needs the right to change the owner - missing where the user has
  only *Modify* (a data disk) - and an end of the program in the middle leaves the files with a foreign group for good. Stability
  comes first (the maintainer's decision).
- **Alternatives**: the change journal (reading it without administrator rights failed with errors 5 and 87, two of the disks have
  none); file numbers of the whole volume (tell what changed, not who did it).

## R2. What makes the marking slow

| 400 files, ms per file | local | network |
|---|---|---|
| create a file | 0.125 | 1.9 |
| create + mark as now | 0.289 | 4.1 |
| create + mark without the volume query, attributes and `SetEndOfFile` | 0.226 | 3.3 to 3.7 |
| mark finished files, 1 thread | 0.212 | 2.8 |
| 2 / 4 / 8 / 16 threads | 0.124 / 0.105 / 0.108 / 0.106 | 1.9 / 1.5 / 1.4 / 1.6 |

- **Decision**: four threads; every file once; the stream is created first and read only when the file has one already; the question
  whether the disk holds marks is asked once per folder; `SetEndOfFile` only for a stream that was there.
- **Rationale**: 555 marked a file in a new folder twice (once as a change, once by the search of the folder) and asked
  `FindFirstFile`, the old mark and the number of each file: 8 ms per file on a network folder.

## R3. How the changes are read to the end without a file of our own

- **Decision**: on a local disk the watch reads until a call stays pending, then takes it back; times come from the clock of the
  system. On a network folder the marker file of 555 stays (the server reports the changes later and has a clock of its own) and
  the time of the folder is put back.
- **Rationale**: a pending `ReadDirectoryChanges` call means that the system's buffer is empty, and local changes are reported by
  the call that makes them. The marker changed the time of the target, also when the unpacker could not be started.

## R4. ReFS

- **Decision**: a reported old name whose new name never comes makes the watch search the folder.
- **Rationale**: ReFS reports only the old name of a rename of letter case (555's verification, Windows Sandbox).

## R5. Where else a command writes

- **Decision**: the target, the archive's folder, every path in the expanded command and in the scripts it names, and what links
  below these folders lead to. Existing folders are watched; a path that does not exist yet, a named file and the target of a link
  are looked at after the end by the time of the last change. System folders below a named folder (Windows, Program Files, ProgramData,
  AppData, the recycle bin) are left out: what changes there is not the unpacker's.
- **Rationale**: looking for links: 8,171 folders 0.9 s; 238,402 folders with 2.5 million files 11.6 s in one thread, 5.5 s in eight.
  It runs after the unpacker has ended: an open folder would refuse the unpacker's rename.
- **Alternatives**: watching the whole volume - marks what other programs write anywhere.
- **Replaced**: the scripts are not read (too much was guessed). The whole volume is watched, but what is not in one of the places is dropped as it
  is read, so elsewhere only a file that was moved out of a place gets the mark, and no open folder is in the way of a rename.

## R6. A server that does not answer

- **Decision**: everything that touches the target runs on a thread; Cancel stops the open calls (`CancelSynchronousIo`) and after
  3 s without progress the program goes on alone. What the thread uses belongs to it; it removes the temporary folder itself.
