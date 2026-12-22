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
| fixed path-sized arrays in the core | 974 | 642, each listed with class and reason (`check_path_buffers.py --summary`); before review 1: 627 - the 15 more are static or global whole-path buffers (configuration load, `DefaultDir`) and value buffers of the size of their limit |
| arrays of the long-path size on the stack | 99 | 0 |
| functions with a stack frame of 32 KB or more (Debug objects, `probe/frames.py`) | 89, largest 592,232 bytes | 1 (`CMainWindow::WindowProc`, 50,304 bytes) |
| GUI probe `probe/pb525_probe.ps1` (`result_before.txt` / `result_after.txt`) | REFRESH-C900, REFRESH-A1200, CONVERT-C300, MFL-A1200, DRIVE-C120, DRIVE-A600, LISTNAME-C120, LISTNAME-A600, APPEND-FAIL, PLUGLONG FAIL | all 40 rows PASS (4db9f381d) |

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

- Buffers of the plug-in interface (file system paths of 2 * MAX_PATH, archive item paths of MAX_PATH): item
  `plug-in-interface-for-long-paths`.
- A tree row's path below the tree's root stays shorter than 780 bytes (`SAL_LISTING_NAME_MAX_BYTES`): it is the row's
  name in every name buffer of the panel; a deeper folder is refused whole with a message. Inbox item
  `tree-view-limit-of-780-bytes-below-the-root`.
- Thumbnails of a folder over 259 bytes: the plug-in thumbnail interface takes MAX_PATH bytes (the same item).
- `GetTempPathW` did not return for a TMP of 261 units or more in a small test: such a TEMP is not supported by Windows itself.

## Review

### Round 1 (three independent reviewers, 311c6a314)

Two MUST, both fixed; nobody found a crash or a memory overrun that a user reaches.

- MUST 1: `DefaultDir` (the remembered folder of a drive) held 259 bytes: "C:sub" and a change of drive went to the root for
  a folder of 87 CJK letters. The reason in the log (plug-ins copy the rows) was wrong - no plug-in reads it. Now any length;
  folders of 260 bytes and more are stored under the new key `Default Directories Long`, because an older version reports a
  longer value of the old key as an error at each start. A child process still gets the root for a folder over the limit of Windows.
- MUST 2: `Configuration.FileListName` (Make File List) refused 260 bytes. Now any length, value `Make File List Name Long`
  for the same reason.
- SHOULD, fixed: a tree cycle test that failed open on low memory; extension lists of plug-ins in `char[300]`; a plug-in
  module name over the buffer; byte limits of Add Plugin and of packer extensions; 8.3 and `\\?\` paths from item id lists; the
  check did not see typedef arrays, std::array, _alloca and local objects of big structures (now refused, self-test).
- NOTE, fixed: a lone backslash in the clipboard names, very long texts in the history menus. Accepted: the error text of a too
  long archive item is shortened in the message (the names are refused whole); the info box height for a path of 32K units.
- SC-004 evidence was missing: the regression rows are below.

Outside helpers: `agy` was at its quota, `codex` ended without a finding; neither counts as a review. A reviewer removed the
folder `%TEMP%\rev525`, the output of another reviewer's probe of the same round; nothing of the repository was touched.

### Round 2 (two independent reviewers, 94690fc69)

One MUST, fixed; the two fixes of round 1 confirmed.

- MUST: Make File List with *Append* deleted the user's own file when the list could not be made (a full disk, a write error; 525
  had added low memory). An older defect, reproduced on the base build (APPEND-FAIL: `<no file>`). Now the file is cut back to
  what it held, with a message on low memory; a file made by the command itself is removed as before.
- SHOULD, fixed: a plug-in stored with a path of 260 bytes or more made versions up to 0.6.1 drop their whole list of plug-ins
  (PLUGLONG on the base build: 0 of 22). The path goes into `DLL Long`, `DLL` holds the file name alone: 0.6.1 keeps all 22.
- SHOULD, fixed: the check saw a big local structure only alone on its line (now also in a list, an array, const, after a brace);
  `SalGetPathFromIDListW` asked for the long form of a plain path, which loses a trailing dot (now the `\\?\` form).
- NOTE, fixed: a failed Cut in Find marked older clipboard content as moved; the drive type on low memory; the history menu text
  cut inside a doubled `&`; Drive Information of a drive mapped to a deep folder. Accepted: packer titles and extension lists over
  259 bytes are skipped by 0.6.1 (as commands since 524); a long folder may return after an older version stored the root.

### Round 3 (one independent reviewer, 4db9f381d): no MUST, no SHOULD

Notes of severity 1-3 only, so the reviewing ends. Done: the probe row APPEND-PART (the first line written, the second refused)
drives the cut-back, which APPEND-FAIL did not. To the Inbox: `make-file-list-append-decides-before-opening` (whether the file
existed is asked before it is opened). Accepted: after 0.6.1 saved its configuration a plug-in with a long path has only its
file name left and has to be added again (0.6.1 clears the key); in `const CBig r1, r2[2];` the check names the first one only
(it fails all the same).

## Regression suite (SC-004)

- First run (Release tree of 311c6a314; cp1250-lpe1 and cp1250-lpe0): 118 PASS, 12 KNOWN, 2 FAIL. The FAIL `copy_unicode` (one in each state) is the known
  defect `copy-refuses-a-file-whose-name-ends-with-a-dot-or-a-space` (the same two files missing, the same error 123); its entry in
  `known-failures.json` still had the count of the test data before 523 added six items (OK=125, now 131) - corrected.
- Final run (Release tree of 4db9f381d, the same two states): 118 PASS, 0 FAIL, 14 KNOWN; the host registry unchanged. The UTF-8 code page
  states (utf8-lpe1, utf8-lpe0) were not run.
