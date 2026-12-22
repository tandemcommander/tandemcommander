# Closing report - 525-fixed-path-buffers

Backlog item: fixed-path-buffers-in-the-core-replaced-by-a-path-type - Fixed 260-byte path buffers in the core replaced by a path type
Outcome: closed

## What changed

- Every fixed path-sized array of the core is listed in `tools/path_buffers.tsv` with its class (path, name, root, system,
  text) and the reason why it stays. The build runs `tools/check_path_buffers.py`: a new array, a long one on the stack, a heap
  buffer not checked for low memory or `sizeof` of one fails it; the number can only fall.
- Users' paths live in heap types (`CSalMaxPathBuffer`, `CSalHeapArray`, `CSalPathBuf`, `CSalHeapString`); a failed allocation is
  an error. Recursive functions hold no 98 KB buffer on the stack.
- For the user: a panel in a folder over 780 characters refreshes by itself; Convert and Make File List work in folders of any
  length; the program remembers the folder of a drive and the list file of Make File List at any length.
- Values longer than an older version can read have registry names of their own (`Default Directories Long`,
  `Make File List Name Long`, `DLL Long`).

### CHANGELOG entry (no `[Unreleased]` section exists - for the maintainer to add)

- **Long folders lost the automatic refresh, and Convert and Make File List refused them** (feature 525): a panel in a
  folder over 780 characters did not show new files until Ctrl+R; *Convert* and *Make File List* failed in folders Windows
  opens; the folder last visited on a drive was forgotten when its path had more than 259 bytes (87 Chinese letters). All of
  them take a path of any length now. *Make File List* with *Append* no longer deletes your file when the list cannot be
  written (a full disk). Limits: plug-ins keep the path limits of their interface, and the tree view refuses a folder 780
  bytes or more below its root.

## Measurements (before / after, commands)

| What | Before (c206c9616) | After (4db9f381d) |
|---|---|---|
| `check_path_buffers.py --list` | 974 | 642, all listed |
| arrays of the long-path size on the stack | 99 | 0 |
| `probe/frames.py`: functions with a frame of 32 KB or more | 89 | 1 (50,304 bytes) |
| `probe/pb525_probe.ps1` | REFRESH-C900, -A1200, CONVERT-C300, MFL-A1200, DRIVE, LISTNAME, APPEND-FAIL, PLUGLONG FAIL | 40 PASS, 0 FAIL |

## Checks

- `check_encoding.py --strict` TOTAL 0; `check_cp_calls.py` OK; `check_path_buffers.py` 0 findings, self-test 9/0; its
  negative control (added buffers in a copy) fails.
- `build.cmd`, `build.cmd full release` and `build.cmd portable` succeed (4db9f381d).
- `saltests`: 662,523 checks, 0 failed.
- Regression suite (Windows Sandbox, Release tree of 4db9f381d, states cp1250-lpe1 and cp1250-lpe0): 118 PASS, 0 FAIL, 14 KNOWN. The states utf8-lpe1 and utf8-lpe0 were not run.
- No UI string, menu or dialog changed: no `.slt` refresh.

## Reviews (findings and what was done)

Three refute-first rounds (`fix-log.md`, *Review*): round 1 two MUST (the remembered folder of a drive and the Make File List name
limited to 259 bytes), round 2 one MUST (Append deleted the user's file), all fixed; round 3 nothing above severity 3. The helpers
agy (quota) and codex (no finding given) did not contribute.

## Owed to a person (the lines added to the release checklist)

- Drive Information of a drive mapped to a deep folder, and the drive bar with a long remembered folder: one check in
  `manual-checks-owed-before-the-next-release`.
- Add the CHANGELOG entry above.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

See `fix-log.md`: overruns by longer text (paste of an archive, file history, dialogs, pack), share roots counted in bytes, a failed
Cut in Find, the stale count of a known failure in `tools/regression/known-failures.json`.

## New Inbox items (slug - title)

- tree-view-limit-of-780-bytes-below-the-root - Tree view refuses an expanded folder whose path below the root has 780 bytes or more
- make-file-list-append-decides-before-opening - Make File List: a file another program makes in the last moment can still be deleted
