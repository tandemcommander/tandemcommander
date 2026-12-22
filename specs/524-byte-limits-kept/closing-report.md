# Closing report - 524-byte-limits-kept
Backlog item: 259-byte-limits-kept - Path limits in the core count bytes instead of characters as Windows does
Outcome: closed

## What changed

Every place the item named (and the ones the reviews found on the same routes) now measures a path as
Windows does - UTF-16 units against the limit Windows has at that place - instead of UTF-8 bytes against
MAX_PATH:

- Compare Directories: folders of any length, all paths on the heap (`src/mainwnd5.cpp`).
- Command line: `-L/-R/-A` of any length Windows opens; a running copy receives them through a
  version-checked hand-over mapping (`TL_CAPS_LONG_CMDLINE_PATHS`), an older copy is not asked and the
  start refuses instead of opening a cut path. `-c` as long as Windows opens it, beside the program or in
  `%APPDATA%`; a relative one that fits nowhere is refused.
- Hot paths of any length (stored, loaded, imported); a longer stored one is no longer read as empty and
  lost at the next save.
- External archivers: 7-Zip (the program's own commands) takes archives, targets and list files of any
  length with the deepest fitting folder as its working folder; RAR and custom archivers 259 units. Pack
  takes a long archive name for an external packer and for a plug-in built for interface 107 or later;
  Unpack a long target for an external unpacker.
- User Menu: list macros, arguments (32,766 units), initial folder (its short form when longer) and icon
  of any length; the batch file starts in the first item's folder.
- Archive Update > Copy Selected To: items over 259 units are copied by the program itself - it asks
  before replacing and replaces through a temporary file (feature 105's safe replace).
- The rescue path ("If the path is inaccessible, go to"): Documents or the configured folder whole.
- The core's folder picker callers hold the picked folder whole.
- The in-place list edit takes 259 units of any letters; owners show a longer stored text marked `Cut`;
  the archivers' auto-configuration searches folders by units.

### CHANGELOG entry (no `[Unreleased]` section exists - for the maintainer to add)

- **Folders whose path has more than 259 bytes - about 87 Chinese or Japanese letters - were "too long"
  in many places although Windows takes them** (feature 524): Compare Directories, `-L/-R/-A/-c` on the
  command line (also handed to a running copy), hot paths, 7-Zip and other external archivers, Pack and
  Unpack with an external archiver (Pack also with the ZIP plug-in), the User Menu, Archive Update >
  Copy Selected To, the "If the path is inaccessible, go to" folder, the folder picker and in-place list
  edits now count a path as Windows does and take what Windows takes at that place. A path that still
  does not fit is refused, never cut. Plug-ins keep the limits of their interface for the extraction
  target and the folder picker; RAR is held to 259 characters.

## Measurements (before / after, commands)

- Before: `probe/result_before.txt` - 20 FAIL rows (every item row) on main 66a4223ab.
- After: `probe/result_after.txt` - `pr524_probe.ps1 -Exe <new> -OldExe <main + seam>` on the hidden
  desktop: 39 rows, 85 PASS / 0 FAIL / 0 NOT DRIVEN; registry restored identical, nothing left running.
- Negative controls on main + the picker seam: ARC-COPYSELTO 3 FAIL, RESCUE 5 FAIL, ELB 3 FAIL, UM 7 FAIL,
  HOT-SAVE FAIL, CFGC-A300 and CFGC-APPDATA-R110 FAIL, ARC-EXTRACT-A250 FAIL, UNPACK-DLG-C300 FAIL,
  PACK-DLG-C300 and PACK-DLG-ZIP150 FAIL; control rows (UNPACK-DLG-ZIP300, ELB-UM-SHORT) PASS on both.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict`: TOTAL 0; `python tools/check_cp_calls.py`: OK.
- `build.cmd` (Debug x64): BUILD SUCCEEDED. No UI string, menu or dialog resource changed: no `.slt` refresh.
- saltests: 662,440 checks, 0 failed (`TestLongLimits524`, the hot path import with its negative control).
- Probe: 85 PASS / 0 FAIL / 0 NOT DRIVEN (above).

## Reviews (findings and what was done)

Four independent refute-first rounds plus a read-only second opinion (codex); details in `fix-log.md`
*Review*:

- Round 1: 2 MUST (`-c` capped at 259 units; Copy Selected To overwrote in place), 2 SHOULD (program path
  in MAX_PATH bytes; a hand-over acknowledged although its paths could not be read) - fixed. The second
  opinion's real claims (Pack/Unpack dialogs, DOS substitute name, hot path import, temporary names,
  picker callers, rescue path, cancel) - fixed.
- Round 2: 1 MUST (`-c` in `%APPDATA%` measured in bytes) - fixed, probe row CFGC-APPDATA-R110; NOTE 1 (User
  Menu batch starting folder) fixed.
- Round 3: 1 MUST (Pack refused plug-in archive names by bytes) - fixed, probe row PACK-DLG-ZIP150; SHOULD 2
  (plug-in extraction target) - interface work, FR-012 says so, Inbox; NOTE 3 (hand-over mapping failure)
  fixed.
- Round 4: no MUST, no SHOULD; NOTEs of severity 1-3 to the Inbox.

## Owed to a person (the lines added to the release checklist)

Five lines in `manual-checks-owed-before-the-next-release` (feature 524): Copy Selected To with the real
picker; Copy Selected To replacing when the copy fails (full volume); the folder picker's Browse routes;
the archivers' auto-configuration under a long folder; assigning a long hot path with Ctrl+Shift+digit.
Also: add the CHANGELOG entry above.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- Find option names held in 2 x MAX_PATH + 10 bytes (a 259-letter CJK name was cut) - 3 x MAX_PATH + 10.
- The in-place list edit owners cut displayed text mid-letter (masks) or overran the buffer (packers'
  lists) - `SalElbDisplayCopyU8` with `Cut`.
- Probe rows that could never pass (ELB-UM-CJK259) or passed without a save (UM-KEEP-SAVE) - fixed, control
  row added.
- Pack's overwrite-aside folder cut at MAX_PATH bytes; `SalGetTempFileName` for a long folder;
  `PackExpArcDosName` overflow; the rescue path's need for a bare drive; `CM_SAVECONFIG` 98 KB stack array;
  User Menu batch starting folder; a failed hand-over mapping ending a start with no other copy running.

## New Inbox items (slug - title)

- `measure-rar-console-at-259-260-units` - Measure the RAR console program at 259 and 260 units and on long paths
- `folder-picker-other-dialogs-refuses-over-259-bytes` - Plug-ins' folder picker refuses a folder of more than 259 bytes
- `appdata-folder-and-folder-shortcuts-in-maxpath-bytes` - Roaming settings folder and folder shortcuts held in MAX_PATH bytes
- `archiver-plug-ins-extract-target-in-maxpath-bytes` - Archiver plug-ins get an extraction target of at most 259 bytes
- `long-path-hand-over-elevated-sender-waits` - Long-path hand-over to a running copy waits 5 s when the copies differ in elevation
- `pack-offers-bare-name-when-other-panel-folder-does-not-fit` - Pack offers a bare archive name when the other panel folder does not fit
- `progress-line-and-archiver-program-name-cut-at-fixed-bytes` - Operation progress line and archiver program name cut at fixed byte buffers
