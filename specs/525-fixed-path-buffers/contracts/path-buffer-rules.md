# Rules for classing and converting a fixed path-sized buffer (feature 525)

Read first: `CLAUDE.md` *Standing rules* (Text and names, Never lose the user's data), `tools/check_path_buffers.py`
(its docstring), `src/common/salpathbuf.h`, `salpath.h`, `salheapstr.h`, `salpathfits.h`, `src/plugins/shared/spl_base.h`
(`CSalMaxPathBuffer`).

## 1. Class every buffer of your files

`python tools/check_path_buffers.py --list` gives them (also `inventory/before.txt`). Read what is written into each one and
what reads it - never decide by the name.

- `path`: a path or part of a path the USER chose can be in it (panel path, file name with path, target, archive, path
  inside an archive, link target, typed text used as a path, a command line holding a path, a temporary file's path when the
  temporary folder is the user's, an expanded variable, a config value that is a path).
- `name`: exactly one component Windows caps at 255 units (needs 3 * 255 + 1 bytes in UTF-8: a smaller `char` buffer that
  gets a name by an unchecked or cutting copy is a defect - enlarge to `3 * MAX_PATH` or move to the heap).
- `root`: drive or share root, volume label, file system name, volume GUID path.
- `system`: folder or file of Windows or this program that is not the user's choice (still never cut: refuse).
- `text`: message, registry key, class name, mask, number.

## 2. Convert

1. **Every array of the long-path size on the stack** (marked LONG, kind `local`) goes to the heap, whatever its class. A
   local object of a structure that contains such an array goes to the heap as well (`new (std::nothrow)`, or the member becomes
   a heap buffer) - see `probe/frames_before.txt` for the frames.
2. **Every `path` local** goes to the heap with full long-path capacity, and the length checks around it that count bytes
   against MAX_PATH go away or count UTF-16 units against the limit Windows has there (`SalPathFitsU8`).
3. `path` **members, globals and statics**: enlarge / move to the heap when all readers are in the core and the change is
   contained; otherwise keep and say in the reason which contract keeps it.
4. Kept without conversion (class `path`, reason names the contract): a buffer whose size is fixed by the plug-in interface
   (`src/plugins/shared/spl_*.h`), a Windows structure (`WIN32_FIND_DATA`, `SHFILEINFO`...), memory shared with another process
   (`tasklist.h`, `shexreg.h`, `salshlib.h` parts), a buffer the crash report or an exception handler uses (no
   allocation there), a value measured by feature 518 / 524 as a 259-unit limit of Windows.

Which type: a buffer some function fills -> `CSalMaxPathBuffer x;`; an extra reserve, `WCHAR`, a double size ->
`CSalHeapArray<char, SAL_MAX_PATH_UTF8 + 10> x;`; a plain copy or a formatted text -> `CSalHeapString` (`Copy`, `Printf`).
A tiny fast path on the stack with a heap fallback is fine where a loop runs per file.

For each converted buffer:

- **NULL check right after the declaration**, before anything else is changed or opened. On NULL do what the function does
  for its other errors: return its failure value, clean up handles exactly as the neighbouring error exits do, `SetLastError(ERROR_NOT_ENOUGH_MEMORY)`
  when the caller reads GetLastError, `TRACE_E(LOW_MEMORY)` where the file does so. Out parameters get their failure values.
  Never go on with an empty or cut path (an empty path given to a delete or a copy names something else).
- **`sizeof(x)` / `_countof(x)`** become `x.Size()` (elements; for WCHAR mind bytes versus elements). Also look for `sizeof` in
  macros, `lstrcpyn(x, ..)`, `_snprintf_s(x, _TRUNCATE..)` (templates that deduced the array size no longer compile), `&x`, `x[...]`.
- **Uninitialised use**: the heap buffer starts as "" and its pointer does not change.
- **`goto` / `switch case` jumping over the declaration** no longer compiles: move the declaration up or add a block.
- **`__try` functions** cannot hold objects with destructors (C2712): keep the object in the caller.
- **Functions that write into the buffer**: check what size they assume. `GetRootPath` writes at most MAX_PATH; a service that
  takes no size and documents MAX_PATH or SAL_MAX_PATH_UTF8 is safe with the bigger one. When the function receives the size,
  pass `x.Size()`. When you pass a long path on to a function that still assumes MAX_PATH, fix that function too
  (in another group's file: tell the lead in your report, and refuse the long path before the call meanwhile).
- **Never cut**: `lstrcpyn` into a path buffer is right only when the source cannot be longer; otherwise test and refuse
  (`IDS_TOOLONGPATH` or the function's error).
- `static` buffers: keep static storage (reentrancy and callers may hold the pointer); a static of class `path` is enlarged to
  `SAL_MAX_PATH_UTF8` (static memory is no stack).
- `register`-like loops per file (worker, directory reading): allocate once outside the loop.
- Behaviour for short paths does not change. No new UI string. No change of the plug-in interface. Comments in English, short,
  `// feature 525: ...` only where the reason is not obvious. Keep CRLF line ends and the UTF-8 BOM. No reformatting.

## 3. Report files

`specs/525-fixed-path-buffers/inventory/<group>.tsv`, tab separated, one line per buffer of `before.txt` in your files:
`file  scope  name  size  count  class  action  reason` - the first five exactly as the scanner prints them (group same
file+scope+name+size into one line with its count); action `kept`, `converted: <type>` or `removed`; the reason is one short English phrase
of at least two words (for kept: why it may stay; for converted: which path flows through). Buffers you add or resize get a line too (as the
scanner prints them now, action `kept`).

## 4. Check

`python specs/525-fixed-path-buffers/probe/compile_one.py <your files relative to src>` after each file (a warning C4018-like that was there
before is fine; a new one is not), and at the end
`python tools/check_path_buffers.py --heap` (nothing for your files) and `--list` (no LONG `local` in your files).
Do not run `build.cmd`, do not commit, do not touch files of other groups, git state, or the registry.
