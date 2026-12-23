# Research: exact names in the plug-ins

Measured on Windows 11 build 26300 with Git 2.51.1; the scripts and raw results are in [fix-log.md](fix-log.md).

## R1 What the shell does with an altered name

- **Decision**: the shell never gets an altered name; the plug-in deletes such an item itself, permanently, after a question.
- **Rationale**: `SHFileOperationW` with the plain `dir.\photo.png` returned 0 and removed `dir\photo.png`; with `\\?\` it returned 124 and
  did nothing. There is no form the Recycle Bin takes.
- **Alternatives**: the 8.3 name (often switched off, and it does not exist for many names); refusing the delete (the user could not remove it at all).

## R2 Which Windows calls take the exact form

- **Decision**: exact form for file calls, `GetDiskFreeSpaceW`, `GetVolumePathNameW`, `StgOpenStorage` and `reg export`; never for a working
  folder; for the shell's type and icon the bare name with `SHGFI_USEFILEATTRIBUTES`.
- **Rationale**: `SetCurrentDirectoryW` and the working folder of `CreateProcess` accept `\\?\...\dir.` and then use `dir`;
  `LoadLibraryExW` as a data file, `ExtractIconExW` and `SHGetFileInfoW` fail for it; the others opened the right item.
- **Alternatives**: none measured to work.

## R3 What Git does with an altered name

- **Decision**: refuse every step that reads, writes or removes an altered name in the work tree; allow steps that only change the index.
- **Rationale**: `git clean -f -- twin.` removes `twin` with `core.protectNTFS` on and off. `git add` fails by default, but stores the
  neighbour's content when it is off. `git stash -u` runs the same clean inside. `git -C rep.` works in `rep`.
- **Alternatives**: forcing `core.protectNTFS=true` for every run - it would stop repositories that hold names such as `aux.c` from working, and it does not help `clean`.
- **Tracked names** (added after review 1, which refuted "a checkout or merge is Git's own business"): with `core.protectNTFS` off a switch,
  merge, rebase, reset, revert or stash pop deletes or overwrites the neighbour (measured, `fix-log.md`). The names that differ between
  the index and the target are compared and the run is refused when one of them has a neighbour on the disk.
- **Limit**: the work trees of submodules are not looked into (the client's own commands leave them out or run in the submodule itself).

## R4 How the build check knows a path is exact

- **Decision**: a token-level scan of the sources of the shipped projects. A path argument passes when it is NULL, a literal, a known converter,
  or a variable that only a known converter fills in the same function; anything else needs a mark.
- **Rationale**: the existing checks (520, 521, 527) work this way, run in seconds and need no compiler; a wrong refusal costs one mark.
- **Alternatives**: a type `CExactPath` for all calls (rewrites about 430 calls and the vendored-style code); `#pragma deprecated` (cannot look at the argument).

## R5 The message

- **Decision**: each plug-in that can refuse has the text in its own language module.
- **Rationale**: the program offers no such service to plug-ins and the interface must not change in this feature.
