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
