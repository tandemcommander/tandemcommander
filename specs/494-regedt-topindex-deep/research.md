# Research - 494 Registry Editor top-index memory

## R1 How long can the remembered path be?

- Decision: up to 511 characters. `ExecuteOnFS` pushes `backupPath`, the result of
  `GetCurrentPathW(newPath, MAX_FULL_KEYNAME)` - the user part `\<root>\<key>` of the current key;
  the plug-in only enters a key through `SetNewPath`, which refuses a user part of 512 characters or
  more (`IDS_LONGNAME`). `MAX_FULL_KEYNAME` = 545 holds it with room to spare.
- Measured at cc7e41fd: probe DEEP reaches a 370-character key by Enter and the next Enter stops the
  Debug build in `wcscpy` ("Buffer is too small"); the Release build has no such check (the bytes
  past `Path` are `TopIndexes` and `TopIndexesCount`, then the rest of `CPluginFSInterface`).

## R2 Grow or refuse?

- Decision: both - capacity `MAX_FULL_KEYNAME`, and `Push` measures the path first; a path that does
  not fit clears the memory (the next go-up then finds nothing and the panel uses its default top).
- Rationale: the item names "MAX_FULL_KEYNAME, bounded copy, or refuses"; growing keeps scroll
  positions for deep keys, the check keeps the class safe for any caller.
- Alternative: `lstrcpynW` (would cut the path - a cut path could match another key's remembered
  path; `CLAUDE.md`: a path is never cut).

## R3 Where the rule lives

- Decision: header-only template `CSalTopIndexMemW<PathCap, Levels>` in `src/common/saltopindexmem.h`;
  `saltests` instantiates small capacities to test the bound and a canary.
- Alternatives: keep it in `fs.cpp` (no test without the GUI).

## R4 Other copies of the class

FTP (`char Path[FTP_MAX_PATH]`, pushes from `FTP_MAX_PATH` buffers), Undelete (`char Path[MAX_PATH]`,
pushes `fs->Path` of `MAX_PATH`), DemoPlug (off, same as Undelete): not affected, unchanged.

## R5 The find / export routes

`StrToWStr(path, MAX_FULL_KEYNAME, "reg")` returns 4 (with the terminator, replaced by `:`); the path
query is then given `MAX_FULL_KEYNAME` at `path + 4` - 4 more than there is. A user part is at most
511 characters, so the real write ends at index 516 of 545: not reachable, but wrong. Pass
`MAX_FULL_KEYNAME - len` (the export command `CMD_EXPORT` already does). Found also in `menu.cpp`
`MID_EXPORT`.

## R6 CMD_FINDFOCUS

`RegOpenKeyExW` succeeds and the handle is never closed (a leaked handle per *Focus*). Close it after
the value query when the open succeeded.
