# G3 before / after harnesses (the store and the Passwords page)

Every store lives in the harness's own scratch folder (`<exe folder>\st\Git Client`, the
user-data folder given to the extracted code through a stand-in `SalamanderGeneral`); nothing
touches `%LOCALAPPDATA%\Tandem Commander` or a portable installation. Build outputs go to scratch.

- `store458.cpp`: the store code of `src/plugins/gitclient/gccred.cpp` (everything from
  `// secrets` to `// sessions`) **extracted** and compiled with shims (the shape of
  `evidence/R2/store.cpp`). Rows: S0 `GcOwnedHere` on a real CDFS file (the image of
  `evidence/R2/mkiso.ps1`, mounted at `H:` with `Mount-DiskImage`); S1 recovery on NTFS (control);
  S2 / S3 the FAT stand-in (the measured owner-Everyone descriptor and `H:`'s volume flags,
  `0x01080005`, no `FILE_PERSISTENT_ACLS`); S4 a newer copy this account cannot decrypt; S5 an
  access-denied lock file (S5b: a held lock is still waited for); S6 a write above 16 MiB; S7 a
  replace left at its temporary file; S8 `~RF*.TMP` files; S9 the refused warning of a path entry
  (R3-7); S10 the lookup of a request without a user (host case, default port); S11 the store's
  state at question time (R2-5); A1-A6 the portable per-computer name and the one-time adoption
  (child runs of the harness with `H_PORTABLE` / `H_GUID` / `H_NOGUID`); review round 1: A7 (V1-2) the
  old file held by another program at the first use, then a write - the old passwords adopted first;
  A8 (N5) the old store's readable older copy removed after the adoption, a foreign one kept; review round 2:
  A9 (V2-2) the old store's lock file a read-only file left behind (child mode `stalelock`), A10 (V2-3) a
  folder that refuses new files - a deny of "create files" for this account set and removed by `icacls`
  (child mode `rofolder`).
- `build.sh <before|head|after> <out folder>`: extracts the code (before: commit `a8916bd1`, head:
  HEAD (review round 1's before), after: the
  working tree, `-DG3_AFTER` for the rows that call functions the fix added) and builds with
  `cl.cmd` (vcvars64).
- `stress458.ps1 -Exe <store458.exe> -Scanner`: `evidence/R2/stress.ps1` against the harness: 3
  processes x 4 threads x 60 adds with a scanner holding the files; `verify` makes one more write,
  then counts lost adds, false failures (an add reported failed that is in the store) and left
  `~RF*.TMP` / `.new-*` files.
- `edits458.cpp` + `edits.cmd <out folder> <repository>`: the saltests rows `TestGitApplyEdits458`
  (`src/saltests/git458_tests.inc`) against the Passwords page's Apply of `a8916bd1` (copied as
  `HeadApply`, `-DHEAD_SHAPE`) and against `SalGitCredApplyEdits`; heap rows of the
  `evidence/R6/heap.cpp` shapes T2 (deleting one of two entries) and T8 (a lookup key of a record
  whose Extra line holds a secret) with a scanning `operator delete`.
- `results.log`: the before / after output.
