# Research: 559-cancel-retry-server

## R1 What "the same, unchanged file" is

- **Decision**: number, size, creation, last write and change time as listed, and a handle for deleting that allows no writer at the same time. The change time may
  differ only when the number of names (hard links) differs too: deleting one name changes it for the others.
- **Rationale**: a program that saves in place changes size or times; one that saves through a new file changes the number. The change time cannot be set
  back by ordinary programs. No sharing of writing shuts out a document that is open for writing just now.
- **Alternatives**: a hash of the content (slow on a server); the last write time alone (kept by some editors); the archive attribute (not on every disk).

## R2 When the list is made

- **Decision**: once, on the thread of the run, when the program and all it started have ended, before the first deletion. A time of the disk taken when the
  program ended shuts out what is newer when the list is made later (an error message was open, the files were moved).
- **Rationale**: until then the unpacker itself writes. Between its end and the list the user could save already.
- **Alternatives**: a list of the archive's content (custom commands: unknown); listing again in every try (that is the defect).

## R3 New target folders

- **Decision**: the numbers of the folders made by the program are read right after they are made; after a failure they go deepest first, only by number and only
  when empty, when the temporary folder in them is gone. A new unpack stops every pending removal, whatever its target is.
- **Rationale**: comparing paths failed for the same place typed in two ways (OTHERNAME) and cannot see another copy of the program (OTHERPROG).
- **Alternatives**: hand-over of the list to the next unpack (558; the defects of this item).

## R4 Retry

- **Decision**: `OPEN_EXISTING`, the same number, at least as many bytes as were written, position set. Else the error again.
- **Alternatives**: remembering a checksum of the written part - the size and the number are enough: nobody else writes a file opened without sharing.

## R5 Calls that a server does not answer

- **Measured** (fix-log): `CancelSynchronousIo` cannot end some calls in reasonable time (558: up to 238 s), so a thread has to be left alone.
- **Decision**: calls go to one helper thread per unpack. The scope is thread-local: worker threads and calls outside an unpack are not touched. While it waits, calls
  of message handlers go directly.
- **Alternatives**: a ping of the server before each phase (the silence can begin in the middle); the whole unpack on a thread (its questions and messages belong
  to the main thread).

## R6 The move

- **Decision**: the progress window with its worker in a thread of its own, modal to the main window. After *Cancel* and 4 s without an end it is hidden, the main
  window is enabled, and the thread ends by itself.
- **Alternatives**: the list of background operations (`ProgressDlgArray`): closing the program would wait for the server.

## R7 Hard links in the target and the mark (rows LINKS-ok-L-M, LINKS-cancel-L-M, severity 1)

- **Decision**: not changed. A file with more than one name gets the mark.
- **Rationale**: the number of names does not tell where the other names are, nor where the content came from: an archive has hard links between its own files, and an
  unpacker that writes into an existing file with a second name elsewhere puts content of the archive there. Without the mark both would lose the protection. The names
  can be listed on local NTFS only (`FindFirstFileNameW`), so a simple check of the count is not enough, which is the condition of the item.
