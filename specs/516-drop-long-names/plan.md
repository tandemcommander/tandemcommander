# Implementation Plan: Drop and paste of files - long names safe, no code-page fallbacks

**Branch**: `516-drop-long-names` | **Date**: 2026-12-21 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/516-drop-long-names/spec.md`

## Summary

One shared, pure reader of the first path of a file-list (`CF_HDROP` / `DROPFILES`) block -
`SalDropFilesFirstPathU8` in `src/common/salclip.{h,cpp}` - bounded by the block's size, counting the
length in UTF-16 units, decoding a narrow list from the ANSI code page and never converting Unicode
into it, returning the whole path as a heap UTF-8 string or a reason (malformed, too long, bad text,
low memory). The user menu bar (`toolbar5.cpp`), the command line (`editwnd.cpp`) and the directory
line (`stswnd.cpp`) use it; the viewer (`viewer3.cpp`) reads its `WM_DROPFILES` name whole with
`DragQueryFileW` (length first) and no code-page fallback. All fixed 260-byte buffers on these routes
become heap buffers. `CCopyMoveRecord` (paste / drop into a folder) stores no name instead of a
code-page or raw-byte one, remembers that an input could not be stored, and its caller refuses the
whole operation.

Maintainer decisions followed (item `## Decisions`):
- **Lengths follow Windows**: every limit is in UTF-16 units and is Windows' own at that place - a
  path of fewer than 32,767 units (`SAL_MAX_PATH_W`) everywhere, plus the command line's own limit
  (the system shell's command-line length the field already enforces) for the text inserted there.
- **One feature, never split**: all five targets and the two sites found on the way are done here.
- The decision on stop counts is about the procedure (not followed as a decision; the batch's local
  instructions apply the same counts).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143
**Primary Dependencies**: WinAPI (OLE drag & drop, `DragQueryFileW`, `MultiByteToWideChar`)
**Storage**: N/A (the user menu item created by a drop is stored as before)
**Testing**: `saltests` (pure reader, boundaries, malformed blocks, narrow decoding); GUI drag & drop
is not drivable on the hidden desktop (no mouse; `WM_DROPFILES` needs an HDROP allocated in the
target process - feature 102) - owed to a person
**Target Platform**: Windows 11 x64
**Project Type**: desktop application (core `salamand`)
**Performance Goals**: no per-mouse-move 96 KB allocation in `DragOver` (buffers held by the drop
target object, allocated once)
**Constraints**: UTF-8 / WTF-8 names (066); never cut a path (097); no `A` API on a UTF-8 path
(`check_encoding.py --strict`)
**Scale/Scope**: 5 source files of the core + `src/common/salclip.*` + `saltests`

## Constitution Check

- I Build reproducibility: no new dependency; `saltests` grows. PASS
- II Backward compatibility: user menu storage unchanged; every path accepted before is accepted
  now (the limits only grow); refusals that were silent stay silent except a too-long path, which
  now says so. PASS
- III Incremental modernization: replaces fixed buffers on the touched routes only. PASS
- IV Windows commitment: limits follow Windows (decision). PASS
- V Plugin architecture: no plug-in interface change (`salclip.h` is core-only). PASS
- VI UI consistency: existing text `IDS_TOOLONGPATH`; no new string, no dialog change - no `.slt`
  refresh needed. PASS

## Design

### D1 - the shared reader (`src/common/salclip.{h,cpp}`)

```
// result codes
SAL_DROPPATH_OK, SAL_DROPPATH_NONE (malformed block or empty list), SAL_DROPPATH_TOOLONG,
SAL_DROPPATH_BADTEXT (narrow bytes invalid in the code page), SAL_DROPPATH_NOMEM
int SalDropFilesFirstPathU8(const DROPFILES* df, SIZE_T blockSize, UINT acp,
                            char** pathU8 /* malloc, NULL unless OK */, int* count /* may be NULL */);
// the IDataObject wrapper (core): GetData(CF_HDROP) + GlobalSize + the function above
int SalGetDropFirstPathU8(IDataObject* dataObject, char** pathU8, int* count);   // shellib.cpp
// command line: does a text of 'insertUnits' fit an edit of 'textUnits' with limit 'limitUnits'
BOOL SalEditInsertFits(int textUnits, int selUnits, int insertUnits, int limitUnits);
```

- The block is validated whole by `SalScanDropFiles` (bounded; -1 = malformed) and additionally
  `pFiles >= sizeof(DROPFILES)` (an offset into the header is not a list).
- Wide: the first name's units are its length; narrow: `MultiByteToWideChar(acp,
  MB_ERR_INVALID_CHARS)` - 0 = `BADTEXT` (refuse rather than guess; `DragQueryFileW` would substitute).
- `units >= SAL_MAX_PATH_W` (32,767) → `TOOLONG`; else `SalWToU8Alloc(name, units)` (WTF-8 keeps lone
  surrogates) → `NOMEM` on failure.
- `acp` is a parameter so `saltests` checks 1252 and 932 decoding deterministically; callers pass
  `CP_ACP`.

### D2 - user menu bar (`toolbar5.cpp`, `CUMDropTarget`)

- `GetPathFromDataObject(IDataObject*, char** path, BOOL* tooLong)`: fake data objects refused as
  before; `SalGetDropFirstPathU8`; exactly one file (count == 1, as the old "second string empty"
  test); `FileExists` (long-path capable) as before. `TOOLONG` → `*tooLong`.
- `DragEnter` / `DragOver`: `insert = ok || tooLong` (the drop shows the message, as the directory
  line does since 097); they only need the yes/no answer, the path is freed at once.
- `Drop`: `tooLong` → `SalMessageBox(IDS_TOOLONGPATH)`, `DROPEFFECT_NONE`; otherwise the name part is
  a pointer into the heap path (no copy), the `$` doubling writes into a heap buffer of
  `2 * len + 1` bytes; `CUserMenuItem` copies both (its `Set` allocates).
- FR-004a: `HitTest`'s expanded program name and `DropTargetFileName` become heap buffers of
  `SAL_MAX_PATH_UTF8` held by the object (allocated once in the constructor; NULL → no paste target,
  as for an expansion failure). `ExpandCommand` already refuses rather than cuts; `CreateIDropTarget`
  binds long paths since 012.

### D3 - command line (`editwnd.cpp`, `CEditDropTarget`)

- `GetNameFromDataObject(IDataObject*, char** path, BOOL* tooLong)`: the private real-path format
  (a path inside an archive or a plug-in file system): a plug-in FS path keeps the plug-in
  interface's limit at that place (`PluginFSConvertPathToExternal` needs `MAX_PATH` after the FS
  name, a `2 * MAX_PATH` heap buffer); any other (an archive path on disk) is taken whole when it has
  fewer than 32,767 UTF-16 units (decision: units, Windows' limit), else `tooLong`;
  `CF_HDROP` → `SalGetDropFirstPathU8`, exactly one file, heap string with room for the root's `\`.
- `Drop`: too long → message; else the existing trailing-`\` rules, convert to UTF-16
  (`SalU8ToWAlloc`, no code-page fallback - the text is UTF-8 by construction now) and insert.
- `InsertText` gets a `isPath` flag: for a path the whole text must fit
  (`SalEditInsertFits(TextLen, 0, len, EM_GETLIMITTEXT)`, after the Alt "name only" trim); not
  fitting → message, nothing inserted (the edit would otherwise cut it). Dropped plain text keeps its
  existing behaviour.

### D4 - viewer (`viewer3.cpp`, `WM_DROPFILES`)

- `DragQueryFileW(h, 0, NULL, 0)` for the length; `len >= SAL_MAX_PATH_W` → message; heap buffer
  `len + 1`; the second call must return `len`; `SalWToU8Alloc`; `SalGetFullName` in a
  `CSalMaxPathBuffer` with its size; `OpenFile`. No `DragQueryFile` (A) fallback. The HDROP of
  `WM_DROPFILES` is the shell's (well-formed), so the documented API is used rather than parsing.

### D5 - directory line (`stswnd.cpp`, `CTextDropTarget`)

- `Buffer` becomes a heap buffer of `SAL_MAX_PATH_UTF8` allocated in the constructor (the
  `WM_USER_CHANGEDIR` handler already takes paths that long - `fileswnb.cpp`); `NULL` → drops refused.
- `GetDirFromDataObject` uses `SalGetDropFirstPathU8` for `CF_HDROP`; `TOOLONG` → `tooLong` (the
  existing message); a path that does not fit `pathSize` → `tooLong` as before; no code-page
  fallback; narrow decoded.

### D6 - copy record (`shellib.cpp`, `CCopyMoveRecord`)

- `AllocChars(const char*)`: `LegacyAToU8Alloc` only (no raw-byte copy); `AllocChars(const
  wchar_t*)`: `SalWToU8Alloc` only (comment: fails only on low memory - every UTF-16 text converts,
  WTF-8). A new member `BOOL Failed` = an input was non-NULL and its result NULL.
- `ProcessClipboardData`: a record with `Failed` is deleted and the loop breaks without `DoCopyMove`
  (as when a record cannot be created); `TRACE_E`. NULL `MapName` from a NULL input stays "no map
  name".

## Project Structure

### Documentation (this feature)

```text
specs/516-drop-long-names/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md, tasks.md, fix-log.md
├── contracts/drop-path-reader.md
└── checklists/requirements.md
```

### Source Code (repository root)

```text
src/common/salclip.h / salclip.cpp   # D1 pure reader + fit rule
src/shellib.cpp / shellib.h          # SalGetDropFirstPathU8 wrapper; D6 CCopyMoveRecord
src/toolbar5.cpp                     # D2
src/editwnd.cpp                      # D3
src/viewer3.cpp                      # D4
src/stswnd.cpp                       # D5
src/saltests/saltests.cpp            # checks
```

**Structure Decision**: core only; the pure part lives in `src/common/salclip.*`, which `saltests`
already compiles.

## Complexity Tracking

None.
