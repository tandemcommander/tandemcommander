# Fix log - 494-regedt-topindex-deep

Backlog item `registry-editor-overflows-its-top-index-cache-below-deep-key` (severity 5, source
`analysis:2026_12_13`, TC-SEC-020 parts 1 and 2, TC-SEC-041 part 4). No maintainer decisions.

## Measurement before (main at cc7e41fd)

- Build: `.\build.cmd` (Debug x64, BUILD SUCCEEDED).
- Probe `probe/topindex494_probe.ps1` on the hidden desktop
  (`powershell -File tools\run_on_hidden_desktop.ps1 -Log ...\result_before.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File ...\topindex494_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label before"`).
  Fixture `HKCU\Software\TcProbe494`: `s\t\u`, and `A\B\C\D` with A = 200 'a', B = 130 'b',
  C = 130 'c' - user parts 239 / 370 / 501 / 503 characters.
  - First run (all messages treated as failures): SHORT PASS / PASS; DEEP stopped at "down 1"
    on three boxes "Unable to finish operation because of too long path name" - see below.
  - Second run (`-Only DEEP`, boxes answered OK and counted): `result_before.txt` - DEEP RUN FAIL
    `down 1 (3 msg); FAILED AT down 2: Microsoft Visual C++ Runtime Library - Debug Assertion Failed!
    ... corecrt_internal_string_templates.h Line: 81 Expression: (L"Buffer is too small" && 0)`;
    END FAIL (ended by the probe). Registry restored, identical hash.
  - The assertion is the secure-CRT template overload of `wcscpy` into the array `Path[MAX_PATH]`
    in `CTopIndexMem::Push` (the second Enter pushes the 370-character path of `A\B`). A Release
    build has no such check: it writes 371 characters into a 260-character array, past
    `TopIndexes` and `TopIndexesCount` (character 360/361 = 'b','b' -> count 0x00620062) and the
    next `TopIndexes[TopIndexesCount++]` writes ~25 MB past the object.
- Reachability: Enter on a subkey (`ExecuteOnFS`, isDir 1) -> `SetNewPath` (allows up to 511
  characters) -> `ChangePanelPathToPluginFS(panel, "reg", "?")` -> on success `TopIndexMem.Push(backupPath)`
  where `backupPath` is the current key's user part (up to 511 characters). Default configuration
  (Registry Editor is on).
- Consumers enumerated (Grep `TopIndexMem`): `fs.cpp` `ExecuteOnFS` (Push, FindAndPop) only.
  Other copies of the class: FTP (`FTP_MAX_PATH` both sides), Undelete (`MAX_PATH` both sides),
  DemoPlug (off) - not affected.
- Find routes (Grep `GetCurrentPathW(path + len`): `fs3.cpp` CMD_SEARCH, `fs5.cpp` OpenFindDialog,
  `menu.cpp` MID_FIND pass `MAX_FULL_KEYNAME` at `path + 4`; also `menu.cpp` MID_EXPORT (not in the
  item). `fs3.cpp` CMD_EXPORT already passes `MAX_FULL_KEYNAME - len`. Not reachable as an overflow
  (user part <= 511 characters, write ends at index 516 of 545).
- `finddlg2.cpp` CMD_FINDFOCUS: `RegOpenKeyExW` handle never closed (one handle leaked per *Focus*).

## Out of scope - the three "too long path name" boxes

Entering a key whose `reg:` path is over 259 bytes shows three boxes: the core asks the plug-in for
its current path into `char[MAX_PATH]` buffers (`CPluginFSInterfaceAbstract::GetCurrentPath`, the
interface's MAX_PATH contract) and the plug-in refuses (feature 380). A fix needs the plug-in
interface (maintainer-owned) - Inbox item (stop-rules rule 11), see *New Inbox items*.

## Decisions

- The memory's capacity becomes `MAX_FULL_KEYNAME` and `Push` measures the path first; a path that
  does not fit clears the memory (never cut) - spec *Clarifications*.
- The rules live in `src/common/saltopindexmem.h` (header-only template) with `saltests` checks.

## Implementation

- `src/common/saltopindexmem.h` (new): `CSalTopIndexMemW<PathCap, Levels>` - the old
  `CTopIndexMem` rules word for word, with `Push` measuring the path first (NULL or
  `wcslen >= PathCap` -> `Clear()`, never cut) and copying with `memcpy` of the measured length;
  `FindAndPop(NULL)` clears like any other non-matching path.
- `src/plugins/regedt/regedt.h`: `typedef CSalTopIndexMemW<MAX_FULL_KEYNAME, TOP_INDEX_MEM_SIZE> CTopIndexMem;`
  (545 characters; the panel's key path is at most 511 - `SetNewPath`); `precomp.h` includes the
  header; the old bodies removed from `fs.cpp`.
- `fs3.cpp` CMD_SEARCH, `fs5.cpp` OpenFindDialog, `menu.cpp` MID_FIND and MID_EXPORT:
  `GetCurrentPathW(path + len, MAX_FULL_KEYNAME - len)`.
- `finddlg2.cpp` CMD_FINDFOCUS: `RegCloseKey(hKey)` after the existence check when the open
  succeeded (the result `ret` is kept as before).

## Checks

- `.\build.cmd` -> BUILD SUCCEEDED (Debug x64; regedt.spl rebuilt).
- `saltests.exe` -> `saltests: 659414 checks, 0 failed` (`TestTopIndexMem494`: the probe's chain
  239 / 370 / 501 characters pushed and popped in the Registry Editor's instantiation, 544 kept,
  545 and 546 refused, a 4000-character path into a 16-character memory refused, canaries intact,
  the continuation / drop-oldest / trailing-backslash / case / long-jump rules, the old 260 size
  refusing the 370-character path).
- Negative control: the length check disabled (`if (false && ...)`) -> saltests stops with
  0xC0000409 (stack buffer overrun detected) - the checks catch a write past the object. Header
  restored, rebuilt, 0 failed again.
- Probe after (`probe/result_after.txt`): SHORT RUN PASS / END PASS; DEEP RUN PASS (down 3, up 3,
  back at the base key - which proves all three levels were entered) / END PASS (exit 0, no
  reports). Registry restored, identical hash. 4 PASS / 0 FAIL (before: DEEP FAIL at down 2).
- `python tools/check_encoding.py --strict` -> TOTAL: 0 finding(s).
- clang-format: the new files formatted; in the changed files the only differences clang-format
  reports are in lines this feature did not touch (fs3.cpp:396, the include comment column of
  precomp.h) - left as they are.
- Top-index values themselves are not observable from a probe (the panel's top index cannot be read
  from outside); the pop order is proven by saltests.

## Translations

None - no UI string, menu or dialog changed.

## New Inbox items

- `registry-editor-shows-up-to-five-too-long-boxes-on-each` - Registry Editor shows up to five
  too-long boxes on each Enter below a 259-byte key (bug, severity 4, long-paths, measure:494):
  measured by this feature's probe (3-5 boxes per step); a fix needs the plug-in interface's
  `GetCurrentPath` (MAX_PATH contract) - stop-rules rule 11.
