# Fix log - 518-path-length-recycle-bin

Backlog item `one-path-length-rule-and-the-recycle-bin-limit` (merged with
`recycle-bin-delete-that-ends-half-done-is-not-reported`). HEAD0 = `1ff0b90a6`.
LongPathsEnabled = 1 on the machine; `src/manifest.xml` declares `longPathAware`.

## Measurements before (step 3)

### By reading at 1ff0b90a6

- `src/fileswn8.cpp` `CFilesWindow::DeleteThroughRecycleBin`: `strlen(itemsFolder) + 1 >= MAX_PATH`
  refuses the whole delete (`IDS_TOOLONGNAME`); `char path[MAX_PATH]`; the `SHFileOperationW` result
  `ret` is never used (`return FALSE; /*ret && !fo.fAnyOperationsAborted*/`).
- `src/finddlg2.cpp` `CFindDialog::OnDelete`: `SHFileOperationW(&fo);` result ignored.
- `src/worker.cpp` `DoDeleteFile`: `useRecycleBin && strlen(name) >= MAX_PATH` ->
  `ERROR_FILENAME_EXCED_RANGE`; `SalRecycleSingleItem` holds the name in `WCHAR[MAX_PATH + 1]` and
  calls `SHFileOperationW` with `FOF_ALLOWUNDO | FOF_SILENT | FOF_NOCONFIRMATION`.
- `src/worker.cpp` `DoDeleteDir`: recycle only when `strlen(name) < MAX_PATH`, else permanent.
  **Not reachable at HEAD**: the only `ocDeleteDir` producer (`fileswn6.cpp`) sets
  `op.TargetName = NULL`; `DoDeleteDir` gets `dontUseRecycleBin = (TargetName != -1)` = TRUE always.
- Reachability: F8 / Delete with "Use Recycle Bin: all" (or none + Shift) -> `FilesAction` ->
  `recycle == 1` -> `DeleteThroughRecycleBin`; "Use Recycle Bin for masks" -> `recycle == 2` -> worker
  script -> `DoDeleteFile` -> `SalRecycleSingleItem`; Find window Delete -> `CM_FIND_DELETE` ->
  `OnDelete(!Shift)`.

### Shell measurement (scratch programs, now `probe/rbmeasure.cpp`, `probe/rbm2.cpp`)

Built with `cl /EHsc /O1` twice: `rbm_lpa.exe` (manifest `probe/lpa.manifest`, longPathAware) and
`rbm_plain.exe` (no manifest). Fixtures under `%TEMP%\tcrbm*`; a file of exactly N UTF-16 units.

| Case | Long-path-aware process | Plain process |
|---|---|---|
| file 250-259 units, fresh process | recycled | recycled |
| file 260-265 units, fresh process | **deleted permanently** (PreDeleteItem flags 0x202, no TSF_DELETE_RECYCLE_IF_POSSIBLE; bin count +0) | recycled |
| file 270-290, after a short item was recycled in the process | recycled | recycled |
| file 299-5000 | deleted permanently | recycled up to 2000 (`$I` stores `\\?\C:\...` whole), 5000 permanent |
| folder (42 units) holding a 300/1000/3000-unit file | **whole folder deleted permanently** | recycled whole (300, 1000), permanent (3000) |
| `[a.txt, folder with deep file, c.txt]` with FOF_NOCONFIRMATION | a recycled, folder **and c.txt** permanent (once the shell destroys one item, the rest of the operation is destroyed too) | - |
| `\\?\` form handed to IFileOperation | E_UNEXPECTED, nothing done | - |
| SHCreateItemFromParsingName | 32,700 units ok, 32,760 E_INVALIDARG | - |

`SHFileOperationW` returned 0 and `fAnyOperationsAborted` 0 in every permanent case above: its
result cannot tell a recycle from a destruction.

Hidden desktop (`tools/run_on_hidden_desktop.ps1`, watcher thread with UI Automation):

- Without FOF_NOCONFIRMATION a deep file: the shell asks "Opravdu chcete trvale odstranit tento
  soubor?" **before** PreDeleteItem; a folder: PreDeleteItem(folder, recycle flag) first, then
  "Chcete tuto slozku trvale odstranit? Slozka obsahuje polozky, jejichz nazev je pro kos prilis
  dlouhy." Answered Yes: the folder and **the short file after it** (`s2.txt`, flags 0x200) deleted
  permanently - the second one without any question. Answered No / closed: nothing deleted,
  Perform = 0x80270000 (COPYENGINE_E_USER_CANCELLED), aborted = 1.
- Veto: returning an error HRESULT from PreDeleteItem for an item without
  TSF_DELETE_RECYCLE_IF_POSSIBLE: the item and everything after it in the operation is untouched,
  Perform returns that HRESULT, aborted = 0, no shell UI (also without FOF_NOERRORUI). Success codes
  (S_FALSE, COPYENGINE_S_USER_IGNORED, COPYENGINE_S_DONT_PROCESS_CHILDREN) do NOT prevent the delete.
- A per-item sink given to `DeleteItem` receives the callbacks of the item's whole subtree.
- A locked file without FOF_NOERRORUI: the shell's "file in use" box (Retry / Cancel) appears;
  Cancel -> 0x80270000, aborted = 1.
- Explorer's manifest (`mt -inputresource:C:\Windows\explorer.exe;#1`) has no longPathAware.

All fixture entries the measurements put into the Recycle Bin were removed afterwards
(`probe/binlist.ps1 -Match '\Temp\tcrbm' -Purge`: 213 entries, by their `$I` original path only).

## Decisions

See spec *Clarifications*. Design: one IFileOperation helper with a per-item veto sink (no system
questions, the program asks), a loop that continues after an item set aside, a report afterwards.

## speckit-analyze

One run: 0 CRITICAL, 0 HIGH. MEDIUM D1 (constitution II - the confirmation now asked by the program
under the system's own condition, and the program's "delete permanently?" question) accepted: a
data-loss fix, justified in plan.md, recorded in CHANGELOG. LOW F1 (state names) fixed in spec.md;
LOW C1 (the before-probe uses the build of `main` at HEAD0) noted.

## Implementation

### T001 - shell item parse limit

`probe/rbm2.cpp` mode `parse`, binary search on a drive path: 32,746 UTF-16 units is the largest
path `SHCreateItemFromParsingName` parses, 32,747 fails with E_INVALIDARG. `SAL_SHELLITEM_MAX_UNITS`
= 32746.

### T002 - before-probe on the build of HEAD0 (`probe/result_before.txt`)

`rb518_probe.ps1 -Expect before` on the hidden desktop, Debug x64 built from the sources of HEAD0:
PASS 9, FAIL 7 (the FAIL rows are the defect, judged by the fixed expectation):

- CYR (folder of 184 units / 324 bytes): refused "Cannot finish operation because of too long name."
  although Windows takes it.
- SETASIDE-NO / SETASIDE-YES (a folder holding a 320-unit item between short items): the program
  asked nothing; the shell asked about the folder, the probe answered Yes - **all five items
  destroyed**, also the short ones after it.
- MASKS-DEEP: the worker refused with "(206) file name too long" (a byte test), nothing recycled.
- MASKS-CYR: the same refusal for a 184-unit folder.
- LOCKED-SKIP: the shell's "file in use" box; after Skip the program reported nothing.
- LOCKED-CANCEL: PASS (nothing lost, no message) - the old code behaves the same.
- FIND (recycle): the shell asked "permanently delete these items (2)?" - the program gave no word
  of the Recycle Bin.
All rows: program alive, registry restored identical, fixture and its Recycle Bin entries removed.

### T003-T012 - the change

- `src/common/salpathfits.h`: `SalUtf16UnitsU8`, `SalPathFitsU8` (CLASSIC 259, EXTENDED 32,766 with
  the prefix, SHELLITEM 32,746, NAME 255). `src/common/salshdelete.h`: item states, the classifier
  `SalShDelAfterOperation`, `SalShDelOperationCancelled`, `SalShDelIsReported`,
  `SalShDelListedCount`. `src/saltests/rb518_tests.inc`.
- `src/salshdelete.cpp`: `CShellDelete` - `IFileOperation`, a progress sink per item that returns
  `HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE)` from `PreDeleteItem` without
  `TSF_DELETE_RECYCLE_IF_POSSIBLE`; Recycle flags `FOF_ALLOWUNDO | FOFX_RECYCLEONDELETE |
  FOF_NOCONFIRMATION` (+ `FOF_SILENT` in the worker), never `FOF_NOERRORUI`; existence checked after
  each operation (fails closed); COM STA initialised and balanced (`RPC_E_CHANGED_MODE` = go on).
  `SalWindowsConfirmsRecycle`, `SalAskDeleteSetAside`, `SalReportShellDelete` (up to 20 paths, whole,
  on the heap, then "... and N more").
- Panel (`fileswn8.cpp`): `DeleteThroughRecycleBin` on `CShellDelete`, the MAX_PATH-byte refusal and
  the `char path[MAX_PATH]` buffer gone, the trailing space / dot refusals kept (message on the heap);
  `FilesAction` asks "move to the Recycle Bin?" (IDS_CONFIRM_RECYCLE) when
  `SHGetSettings(SSF_NOCONFIRMRECYCLE)` is FALSE. The unused `DeleteThroughRecycleBinAux(W)` removed.
- Worker (`worker.cpp`): `SalRecycleSingleItem` on `CShellDelete` (silent, one item); a set-aside item
  gives the delete's error box "The path is too long for the Recycle Bin; the file was not deleted."
  (Retry / Skip / Skip all / Cancel); the byte test of `DoDeleteFile` and of the (unreachable) recycle
  branch of `DoDeleteDir` removed - no permanent fallback.
- Find window (`finddlg2.cpp`): `OnDelete` on `CShellDelete`; the confirmation when Windows asks;
  Shift+Delete = permanent with the system's own question (as before); report; list updated.

### Fix attempts (probe after)

1. First run of the after-probe: PASS 13, FAIL 3.
   - FIND: the short `s.txt` was set aside with the deep file. Cause (measured by the result): a FILE
     the system cannot recycle makes it deliver every item of the same operation without the recycle
     flag (a folder holding a deep item does not - SETASIDE rows). Fix: the items of a classic length
     run together, each longer one in an operation of its own, and each set-aside item is tried once
     more alone (also covers the system's moving limit, 259 fresh / ~290 warm).
   - LOCKED-SKIP: the skipped locked file was not reported. Cause: `GetAnyOperationsAborted` is TRUE
     after a Skip too, so the run was taken for a cancel. Fix: a cancel only by the operation's
     result code (COPYENGINE_E_USER_CANCELLED / ERROR_CANCELLED); saltests changed accordingly.
   - MASKS-DEEP: the probe itself closed the worker's progress window (Minimize / Pause / Cancel taken
     for a question) and answered "cancel the operation?" Yes - a probe defect (the before-run shows
     the same). Fix: `Serve2` leaves a dialog with the Pause button (158) alone.
2. Second run: **PASS 16, FAIL 0** (`probe/result_after.txt`). Registry restored identical, fixture
   and its Recycle Bin entries removed, no reports.

Negative control: the same probe on the build of HEAD0 (`probe/result_before.txt`) fails 7 rows -
CYR, SETASIDE-NO / -YES (all five items destroyed), MASKS-DEEP, MASKS-CYR, LOCKED-SKIP, FIND.

### Checks

- `.\build.cmd` BUILD SUCCEEDED; `.\build.cmd full` BUILD SUCCEEDED.
- saltests: 662,043 checks, 0 failed (rb518: `TestPathFits518`, `TestShellDelete518`).
- `python tools/check_encoding.py --strict`: TOTAL: 0 finding(s).

### Not driven (owed to a person)

- The program's own "Are you sure you want to move ... to the Recycle Bin?" appears only when
  Windows' "Display delete confirmation dialog" is on; on this machine it is off
  (`SSF_NOCONFIRMRECYCLE` = TRUE) and the probe does not change the user's shell settings.
- Find window Shift+Delete (permanent, the system's own question): needs a real Shift key.

## Translations (stop-rules §2.13, module `salamand`)

0. New ids: IDS_CONFIRM_RECYCLE 14152, IDS_SHDEL_SETASIDE 14154, IDS_SHDEL_NOTDELETED 14160,
   IDS_SHDEL_ANDMORE 14161, IDS_RECYCLE_TOOLONGFILE 14162; no changed ids.
1. `build_langs.cmd --export-templates --module salamand`.
3. Dry run: 5 unique gaps, ~335 chars per language (8 languages).
4. Merge `--formality prefer_more --budget 7360`: 3,296 DeepL characters, 0 validation failures.
   **DeepL quota left: 5,477 of 500,000 characters** - the maintainer should know before the next
   runs that translate.
5. Read back; pinned (`ui-overrides.json`, `_feature_518`): cs / sk the Recycle Bin capitalised as the
   module writes it (Koš), cs 14162 meant "the path to the bin is too long"; fr / es 14152 had lost the
   space after `%s` ("%svers", "%sa a la") - now in the form of the module's Delete question; fr
   Corbeille, hu lomtár, es Papelera as the module names them. Merge again (pins applied as human).
6. `slt --verify`: round-trip byte-exact (306 files). 7. `build.cmd full` BUILD SUCCEEDED.
   Layout drift: none (the diff holds only the 5 rows per language).
