# Research: Mark only files unpacked into the target folder

Measured on the Debug x64 build of `1f19a3b04`, target on a local disk and on `\\localhost\D$`; program `probe/facts558.cpp`.

## R1. How the files of the unpack are found in the target

- **Decision**: a watch of the changes, read at the root of the target's volume or share and kept only for the target; when the watch
  cannot tell, the target is searched by the time of the last change.
- **Rationale**: a search alone would read the whole target after every unpack (238,000 folders on a server: 30 s) and would mark a
  file that was only renamed (a rename changes the change time). An open handle on the target itself stops a script from renaming
  a folder above it; the root of a volume is in nobody's way.
- **Rejected**: search only (above); a watch of the target (blocks renames); the exact way through the NTFS journal (needs rights).

## R2. What the watch keeps

- **Decision**: two sets of names below the target: files written or arrived, folders arrived or renamed (searched whole by time). Nothing is
  followed when it moves: whatever comes to the target counts as written, unless it was just taken out of the target and nobody had
  written to it. That is known by the file number (NTFS) or, without numbers (ReFS, servers), only for a rename reported in two
  consecutive changes.
- **Rationale**: every doubt ends on the side of the mark; the state machine of 557 (places, followed moves, short names resolved
  while the program runs) is not needed for one place.
- Short (8.3) names: below the target the path opens the same file, but then no file counts as untouched any more; above the target
  the watch gives up and the target is searched.

## R3. The start time

- **Decision**: the change time of the program's own temporary folder, made in the target just before the run.
- **Measured**: files made after it: 0 of 300 had an older time, locally and over the network (219 equal). It is the clock of the
  server itself, so the hidden `~tc` files 555 made in the target to ask the clock go away.

## R4. The end of the watch

- **Decision**: a file made and deleted in the program's temporary folder; once its change is reported, all earlier ones are. One way for
  local disks and servers, and unique for every unpack (555 / 557 used one name for several unpacks at once and could take the
  file of another unpack for their own: evidence 3 of the item).

## R5. A target that is renamed or replaced

- **Measured**: locally the folder is found by its file number after a rename (deleted: error 87); over a network opening by number
  fails (error 123), but the number itself can be read and compared.
- **Decision**: at the end the path is opened again and its number compared. When it is another folder, or a folder at or above it was
  moved, both it and the original one are searched by time. The original one is found by its number, on a server by the names
  the watch reported, checked by the number. Not found and not known to be deleted: the user gets the message.

## R6. Cancel

- **Measured**: one `CancelSynchronousIo` took 238,062 ms when a server held the file (error 121). In the program 241 and 244 s in the
  verification of 557, at once in two runs of this feature: it depends on the state of the connection.
- **Decision**: *Cancel* on the main thread sets a flag and starts, for each thread at work, a thread that calls `CancelSynchronousIo` until
  that thread has ended. No lock is held during the call.

## R7. The end of the unpacker's processes and the temporary folder

- **Measured**: `Cancel` while 7-Zip writes to the server: 3.8 to 11.9 s without an answer; the wait for the ended process and the removal
  of thousands of files were on the main thread.
- **Decision**: the job is ended by one call that does not wait; the thread of the run waits for the processes and then removes the folder,
  for every unpack, also of an archive without the mark. The main thread waits for the removal only a moment, so
  that a small folder is gone before the panel is read again.

## R8. The mark of the archive

- **Decision**: read by the thread before the program is let run (it can delete the archive); the archive can be on a slow server too.
