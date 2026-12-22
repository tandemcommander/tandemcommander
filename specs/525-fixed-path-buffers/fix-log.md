# Fix log - 525-fixed-path-buffers

## Before (c206c9616)

- `python tools/check_path_buffers.py --list`: 974 fixed path-sized arrays, 130 of the long-path size.
- `probe/frames.py` on the Debug objects: 89 functions with a frame of 32 KB or more, largest 592,232 bytes (`probe/frames_before.txt`).
- `SalPathToWExtAlloc` refuses a relative path of 520+ units (WCHAR full[2 * MAX_PATH]).
- `snooper.cpp` cuts a panel path at 780 characters (converted through CP_ACP then): the panel's automatic refresh is lost there.


Process note: `tasks.md` was written directly from the plan (not through the speckit-tasks skill); analyze ran on it: 8/8 requirements covered, 0 CRITICAL / HIGH.

## Decisions and findings while working

- The check's first scanner skipped the body of every function returning `char*` (34 arrays, 4 of them long); three of the
  conversion agents found it independently. Fixed, a fixture added to the self-test, cross-checked against a plain grep
  (the rest of the difference is commented-out code and `extern` declarations). `inventory/before.txt` is the corrected list.
- saltests with `pb525_tests.inc`: 662,338 checks, 0 failed (built apart from the tree).
- The core was converted in seven groups (`inventory/groups.txt`); what happened to each buffer of `inventory/before.txt`
  is in `inventory/A.tsv` .. `G.tsv` (converted / grown / removed / kept with a reason). `tools/path_buffers.tsv` was built from them.

## After

| What | Before (c206c9616) | After |
|---|---|---|
| fixed path-sized arrays in the core | 974 | 627, each listed with class and reason (path 133, name 133, root 65, system 124, text 172) |
| arrays of the long-path size on the stack | 99 | 0 |
| functions with a stack frame of 32 KB or more (Debug objects, `probe/frames.py`) | 89, largest 592,232 bytes | 1 (`CMainWindow::WindowProc`, 50,304 bytes) |
| GUI probe `probe/pb525_probe.ps1` (`result_before.txt` / `result_after.txt`) | REFRESH-C900, REFRESH-A1200, CONVERT-C300, MFL-A1200 FAIL | all 16 rows PASS |

- Symptoms the probe shows: the panel did not see a new file by itself in a folder over 780 characters; Convert ended with
  "file name too long" in a folder of 300 CJK letters; Make File List said "Expanded string is too large" for a path of 1,206 characters.
- TREE-200 (F5 of 200 nested folders) and the 700-character refresh are controls: they passed before too.
- Negative control of the check (a copy of the tree): an added `char path[MAX_PATH]`, a `char big[SAL_MAX_PATH_UTF8]` on the
  stack and a heap buffer without a NULL test give 3 findings, exit 1; a list count higher than the source asks to lower it.
- `tools/check_encoding.py --strict`: TOTAL 0; `check_cp_calls.py`: OK; portable edition (`build.cmd portable`): built.

## Findings fixed on the way (severity 5 or less)

- A share root was counted and cut in bytes (258): roots go into `SAL_ROOT_PATH_SIZE`, `SalUNCRootFitsU8` counts units (saltests).
- Overruns of fixed buffers by longer text: the paste error text of an archive (`salshlib.cpp`, `char text[1000]` + `sprintf`),
  opening a long name from the file history, `olespy.cpp` DumpLeaks, one-byte or template overruns in dialogsp.cpp, pack2.cpp, zip.cpp.
- Copy from an archive to the clipboard refused an archive whose name was over 259 bytes: `CSalShExtPastedData` holds any length.
- A drag of one archive item offered no path for the directory line over 519 bytes: any length now.

## Kept on purpose

- `CMainWindow::DefaultDir` (the remembered folder of a drive): plug-ins copy a row into `MAX_PATH` buffers; a longer folder is
  stored as the drive's root, never cut (feature 011).
- `Configuration.FileListName`: older versions share the registry key and read it into `MAX_PATH`; a longer one is refused in the dialog.
- `GetTempPathW` did not return for a TMP of 261 units or more in a small test: such a TEMP is not supported by Windows itself.
