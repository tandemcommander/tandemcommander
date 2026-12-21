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

## Review

### Second opinion (CLAUDE.local.md helpers, not a review round)

- `agy`: at its usage limit (quota reached), no answer.
- `codex exec -s read-only`: 4 MUST, 8 SHOULD, 2 NOTE (`git status` unchanged). Each checked in the
  code; handled with review 1 below (C1-C13).

### Review 1 (independent agent, refute-first)

Re-ran the probe (16 PASS), saltests; built its own long-path-aware driver with the same sink rule:
for every folder shape (short files before the deep one, nested, `[x, folder, y]`, two folders,
262-unit deep file, cold and warm) the shell offers the folder with the recycle flag, then its first
child without it, and the veto stops there - nothing touched. SC-001 holds. Findings:

- **MUST-1** one shell operation (~2 s) per item the system will not recycle: 100 network items in the
  Find window 233 s, 30 files of 266 units 102 s, 1,000 such files ~1 h before the question. Fixed:
  (a) items on a drive without a Recycle Bin (removable, remote, CD, RAM disk - the panel's rule of
  062) are set aside before any operation; (b) the longer-than-classic items run shortest first, each
  alone, and once a FILE of L units is set aside the longer files are set aside without an operation;
  (c) the retry runs only for an item set aside in an operation of several items where nothing was
  done. New probe row LONGMANY (30 files of 275 units): one question after 6.8 s, all kept.
- SHOULD-1 / codex C12: the question blamed path length for every refusal (network, a file over the
  bin's size, a drive set to delete at once). Fixed: IDS_SHDEL_SETASIDE and IDS_RECYCLE_TOOLONGFILE
  name both causes ("their paths are too long for it, or their drive has no Recycle Bin").
- SHOULD-2 / codex C2: Find handed names ending with a space or a dot to the shell, which trims them
  and may delete ANOTHER item. Fixed in `CShellDelete::Run`: such a path is never handed over (failed,
  reported with "invalid name") - for every caller.
- SHOULD-3: two Recycle Bin entries of this run's measurement (`tcrbm_skip\m\a.txt`, `warm.txt`, rbm2
  mode `skip` at 04:06) were left - purged (`binlist.ps1 -Match tcrbm_skip -Purge`).
- NOTE-1 / codex C5: `RPC_E_CHANGED_MODE` no longer goes on in another apartment - the items fail
  (reported), nothing is deleted.
- NOTE-2 / codex C6: the sink allocation is guarded; a failed one fails only its item.
- NOTE-3: the worker text now says "item".
- NOTE-4: the decision item's recommendation now follows the maintainer's decision 2 (A), B stated as
  the choice without a new binary.
- NOTE-5: CHANGELOG at closing (step 8). NOTE-6: recorded (z.txt recycled although the user cancelled
  at l.txt - the shell's order; nothing lost).
- **Incident**: the reviewer recycled a 4 TB sparse file into the C: Recycle Bin (quota case);
  afterwards its own entries were gone. Six older entries of the maintainer's bin have a `$I` but no
  `$R` file (dated 2024-08-03, 2026-05-18 x4, 2026-07-20) - whether they were like that before cannot
  be told (the USN journal needs admin rights); listed for the maintainer.

Further codex findings, checked and handled:

- C3 (PerformOperations may return success after a cancel - Microsoft's documentation): an operation
  aborted without a cancel code and without the program's veto now stops the run - no further
  operation; items not reached are reported as not deleted (`SalShDelOperationStopped`, saltests).
- C4: the worker turned the user's Cancel of the system's box into an ordinary error (Retry / Skip;
  with Skip all chosen it went on). Now `ERROR_CANCELLED` from the recycle ends the delete.
- C7 + own finding: the classifier assumed the shell takes items in the given order. Now per item:
  saw a PreDeleteItem, vetoed, the cancel point (cancel result or the last PreDeleteItem); an item not
  reached in an operation that ended at a veto is pending again; on a cancel an item the shell had
  taken (skipped, still there) is reported, the cancel point and the untouched ones are not.
- C8: a genuine ERROR_FILENAME_EXCED_RANGE of the shell is kept as the reason unless that sink vetoed;
  an operation's failing result is the reason of a failed item without its own.
- C9: `SetOperationFlags` failing = nothing deleted, items failed with its result.
- C10: a path over 400 units is shown in a question or report as its first 120 and last 200 units
  with "..." (whole characters, `SalShDelDisplayCut`, saltests) - the box stays on the screen.
- C11: a selected item that is already gone when its operation starts (inside a folder recycled
  before) is done, not "failed".
- C1 (the flag could change after PreDeleteItem): not reproduced - the reviewer's driver and the
  probe show the shell decides per item before the delete; no change (NOTE).
- C13 (allocation per operation over all items): the operations now allocate per selected item only.

Checks after the fixes: build and `build.cmd full` BUILD SUCCEEDED; saltests 662,059 checks, 0 failed;
encoding guard TOTAL 0; probe **PASS 18, FAIL 0** (`probe/result_after.txt`, LONGMANY added).
Translations of the two reworded texts: written by hand and pinned in all eight languages (the DeepL
quota is nearly used up); the merge then had 0 gaps, `slt --verify` byte-exact.

### Review 2 (independent agent, refute-first)

Review 1's fixes hold (decisions, `salpathfits.h` limits, the drive precheck, shortest first, the
retry rule, Cancel in the worker, the trailing space/dot check, display cut only in boxes); SC-001
holds. Findings:

- **MUST-1** a drive that reports as a fixed disk but takes nothing into the Recycle Bin (a SUBST
  drive - `MyGetDriveType` resolves it to `DRIVE_FIXED`; by the same mechanism a drive set to "Don't
  move files to the Recycle Bin", not measured) cost one operation per item, re-adding the rest each
  time: 200 files 71 s (reviewer's probe row), 300 items 141 s in a replay. Fixed: an item the shell
  refused itself (its own first PreDeleteItem, `RefusedSelf`) among others is tried alone at once;
  refused alone too, with a classic-length path and smaller than any Recycle Bin (1 MB; walked at most
  4,096 entries for a folder), it shows that its volume takes nothing (`SalShDelVolumeRefuses`,
  saltests) - every other pending item of that volume (key: the root as written + Windows' mount point;
  a SUBST drive has none, measured with `GetVolumePathNameW`) is set aside without an operation. New
  probe row SUBSTMANY (200 files on a SUBST drive): **7.4 s**, one question, all kept. Negative
  control (the rule switched off, rebuilt): FAIL (no question within the probe's wait, the program
  busy).
- **SHOULD-1** after the user skipped a file in use, `GetAnyOperationsAborted` stopped the run: the
  longer items were never tried and were reported "not deleted" without a reason. Attempt 1: a skip =
  an item taken, still there and not the operation's last PreDeleteItem - new probe row LOCKED-SKIPLONG
  ([a.txt, l.txt in use, a 300-unit file], Skip) still FAILED: the locked file was the last item of the
  classic batch. Attempt 2 (kept): a skip = an item whose own PostDeleteItem came with a result that is
  no cancel code and that is still there (`SalShDelOperationStopped(..., anySkipped)`, saltests);
  LOCKED-SKIPLONG PASS (the long file is tried and, after the warm-up, recycled), LOCKED-CANCEL still
  PASS. Negative control (the skip rule off): FAIL - the long file reported "not deleted".
  Remaining case: should PerformOperations return success after a Cancel whose item got a non-cancel
  result, the next operations still run (each with the shell's own progress and Cancel; the veto
  still holds - nothing is destroyed).
- NOTE-1 (many folders each holding a deep item: one operation each): accepted - a folder's limit is
  the depth of what it holds and only the shell knows it; the folder itself is offered with the
  recycle flag, so it is not retried a second time when the volume rule does not apply. Recorded.
- NOTE-2 (masks mode on a SUBST drive: an error box per matching file until "Skip all", where before
  518 they were destroyed silently): accepted, in the changelog text.

Checks after the fixes: build BUILD SUCCEEDED; saltests 662,067 checks, 0 failed; encoding guard
TOTAL 0; probe **PASS 22, FAIL 0** (`probe/result_after.txt`, rows SUBSTMANY and LOCKED-SKIPLONG
added; registry identical, no Recycle Bin entries left).

### Second opinion on 53fa9e45b (codex, read-only; `git status` unchanged)

Each claim checked in the code; handled:

- C-MUST1 a skip before a Cancel hid the Cancel when PerformOperations returns success: now an item
  whose PostDeleteItem carried a cancel code makes the operation cancelled
  (`SalShDelOperationCancelled(hr, anyItemCancelled)`, saltests).
- C-MUST2 (= review 3 SHOULD-1) the length shortcut of the long items was one limit for all volumes
  and learnt from any refused file (one too big for the bin, or on a SUBST drive): now per volume and
  learnt only from a file smaller than any Recycle Bin.
- C-MUST3 the volume inference: an item inside a `$Recycle.Bin` folder no longer counts; a folder
  whose deep content is refused is not `RefusedSelf` (measured: the folder itself is offered with the
  flag); a bin smaller than 1 MB by a percentage policy on a tiny drive would make the rule ask about
  items it could recycle - nothing is lost (the question, default No); recorded as a limit.
- C-MUST4 a failed `GetVolumePathNameW` gave every such path of a drive one key: now a failed lookup
  gives a key only for a drive `QueryDosDeviceW` shows to be a SUBST drive, else unknown (never
  matches); the buffer is the path's length + 32,768 (a junction may name a longer mount point);
  `\\?\` and `\\.\` forms are unknown.
- C-SHOULD the low-memory path of `RunAlone` could loop: an item still pending after its own operation
  is failed (E_OUTOFMEMORY). A selected reparse point is never "known small". Find handles and
  converted names are released also when a std::string throws. The set-aside by volume is checked per
  item at selection, not by a scan of all items per operation. A failed `GetAnyOperationsAborted` is
  taken as "aborted" (fails closed). Not changed: the first PostDeleteItem of a folder sink is the
  folder's own (measured order: Pre folder, Post folder, then children) - a Cancel at a child sets
  `CancelSeen` and now cancels the operation.

### Review 3 (independent agent, refute-first; reviewed 53fa9e45b with the shell driver `%TEMP%\rv518\drv.cpp`)

- **MUST-1** a batch mixing volumes: one item the system will not recycle (a SUBST file, a file over
  the bin's size) made the shell offer the batch's first item without the flag; that item then
  recycled alone, the volume rule never fired, every round took one item: 100 C: files + 1 SUBST
  file = 201 operations, 18.3 s (driver). Fixed: the classic items run in one batch per volume key;
  when a refused item recycles alone, the rest of its batch is halved (the cause is found in a few
  operations). New probe row MIXEDVOL (Find window, 100 C: files + 1 file of a SUBST drive, the SUBST
  path last): **4.5 s**, 100 in the bin, the SUBST file asked about and kept. Negative control (one
  batch, no halving, rebuilt): FAIL - 4 of 100 in the bin when the probe gave up, the program busy.
- SHOULD-1: the length shortcut - fixed with C-MUST2 above.
- SHOULD-2: the working tree changed during the review (this run's fixes of the second opinion) -
  expected; the next review covers them.
- NOTE-1 a 250-unit file whose bin copy would pass 259 units is recycled with the flag (no misfire).
  NOTE-2 checks that hold: junction recycled as the link, a permanent delete of a 1,257-unit tree, the
  `.slt` format specifiers, UNC precheck, worker Cancel, `salpathfits.h` limits, the subject buffer.

Checks after the fixes: build BUILD SUCCEEDED; saltests 662,068 checks, 0 failed; encoding guard
TOTAL 0; probe **PASS 24, FAIL 0** (row MIXEDVOL added; registry identical, no Recycle Bin entries
left).

### Review 4 (independent agent, refute-first; HEAD 6183da6b7, full probe re-run: 24 PASS)

Refuted on the way: a Cancel in the system's progress window (1,500 files) ends with
`ERROR_CANCELLED`, aborted 0, no skipped items - taken as a cancel, no report. Findings:

- **MUST-1** the drive-type precheck classified the ITEM with `MyGetDriveType`, which follows reparse
  points: a symbolic link on C: to a network folder was set aside ("no Recycle Bin") and Yes would
  have deleted it permanently, although Windows recycles the link (PreDeleteItem flags 0x282; the
  target untouched) - against decision 2. Fixed: the type is that of the path's ROOT
  (`ShellDeleteRootType`, `GetDriveTypeW` of "X:\" or "\\server\share\"); only removable, CD and
  RAM-disk roots are set aside up front. New probe row LINKNET (a link to `\\localhost\C$\...`): the
  link in the bin, the target kept, no question. Negative control (the old precheck, rebuilt): FAIL -
  the link kept and asked about.
- SHOULD-1 every network item was set aside up front, although Windows recycles a redirected folder
  of the user on a share: network roots now go to the shell; one refusal sets the rest of the share
  aside (the volume rule; on a network root the size is no condition - one large file must not cost
  an operation per item; a redirected folder's bin smaller than that file makes the rule ask about
  the other items, nothing lost). A failed `GetVolumePathNameW` on a network root keys by the root.
  New probe row NETMANY (Find, 30 files through `\\localhost\C$`): one question after 4.3 s, all kept.
- NOTE-1 (`MyGetDriveType` compares bytes) - no longer used by 518.
- NOTE-2 the 259 / 260 measurement covers LongPathsEnabled = 1 (the process is long-path-aware);
  LongPathsEnabled = 0 (the Windows default) makes the process behave as the plain one measured in
  step 3 (the shell recycles up to ~2,000 units): the veto then simply never fires for those lengths,
  and the probe rows LONGMANY / SETASIDE would see the items recycled. Recorded as such; not measured
  separately (changing the system setting is not this run's).
- NOTE-3 the question named two causes; a file larger than the Recycle Bin is a third measured one.
  Fixed (severity 2, rule 11): IDS_SHDEL_SETASIDE / IDS_RECYCLE_TOOLONGFILE now say "their paths are
  too long for it, they are too large for it, or their drive has no Recycle Bin"; the eight
  translations written by hand and pinned (no DeepL); merge 0 gaps, `slt --verify` byte-exact.
- NOTE-4 paths of 32,747 - 32,766 units are reported "too long" even after Yes (the shell cannot parse
  them; Explorer cannot delete them either) - recorded as a limit.
- NOTE-5 the format specifiers of all eight languages hold.

Checks after the fixes: `build.cmd full` BUILD SUCCEEDED; saltests 662,068 checks, 0 failed; encoding
guard TOTAL 0; probe **PASS 28, FAIL 0** (rows LINKNET and NETMANY added).

### Review 5 (independent agent, refute-first; HEAD ec60e2725)

- **MUST-1** `GetVolumePathNameW` names the volume of the path, not where a link leads: a file reached
  through a directory link on C: to a network folder (`lv2\a_ln\t.txt`, found first in the Find
  window) was refused, its key was `C:\|C:\`, and the volume rule set all 20 C: files aside (Yes
  would have deleted them permanently although Windows recycles them); the length shortcut had the
  same flaw. Fixed: an item whose path goes through a folder that is a link (a reparse point that is
  not a volume mount point - `GetVolumeNameForVolumeMountPointW`) gets an unknown key: never learnt
  from, batched with the other unknown items (the halving finds a refusal there); the key is computed
  once per folder. New probe row LINKVOL: before the fix (HEAD build) **FAIL** - 0 of 20 C: files in
  the bin, all asked about; after: **PASS** - 20 in the bin, only `t.txt` asked about.
- NOTE-1 removable / CD / RAM-disk roots are still set aside up front: the panel's rule 062 (never
  recycled there before 518); a redirected known folder on a removable drive is not handled in the
  Find window - recorded as a limit (no removable drive to measure).
- NOTE-2 on a network share one refusal sets aside also items of a redirected folder of the same
  share - they are asked about, nothing lost; recorded with the network limit of review 4.
- NOTE-3 masks mode clears the read-only attribute before recycling (as before 518, now for a
  set-aside file too) - pre-existing behaviour, strictly better than the silent permanent delete.

Checks after the fix: build BUILD SUCCEEDED; saltests 662,068 checks, 0 failed; encoding guard
TOTAL 0; probe **PASS 30, FAIL 0** (row LINKVOL added).

### Review 6 (independent agent, refute-first; HEAD e788637bc)

Refuted on the way: folders of 246 - 259 units are refused at their child, never themselves (the
directory limit cannot set a drive aside); a name with an unpaired surrogate is recycled with the flag.

- **MUST-1** (severity 5, speed): the volume rule learns only from an item smaller than any bin, so a
  SUBST drive of files of 1 MB and more still cost two operations per file (100 files 25.7 s, 250
  files 104 s). Fixed twice over: on a SUBST drive (`QueryDosDeviceW`) the size is no condition, as on
  a network root; and in general a file refused itself, alone, at a classic length gives its volume a
  size limit - every file there at least as large is set aside without an operation
  (`SalShDelSizeRefused`, saltests: "no Recycle Bin" and "larger than the bin" both refuse every larger
  file) - and the smallest file left on that volume is tried alone at once: refused too, the volume's
  remaining files follow it. New probe row SUBSTBIG (150 files of 1.1 MB on a SUBST drive): before
  (HEAD build) **FAIL** - the program still busy when the probe gave up; after **PASS 7.2 s**; and
  with the SUBST waiver switched off (the size path alone, rebuilt) **PASS 7.2 s**.
- NOTE-1 the root type is now read once per root (a network root took ~1 ms per item);
  `GetVolumePathNameW` per folder (~1.5 ms local, ~7 ms over a share) is left - accepted.
- NOTE-2 a drive set to "Don't move files to the Recycle Bin" is not measured (the system's settings
  are not this run's to change): if the shell set the recycle flag there and deleted anyway, the
  delete would be the user's own setting, as in Explorer. Recorded as a limit and a person check.

During this round the maintainer's own copy (the installed 0.6.1) ran for a while: no probe ran then
(each run checks first); the full probe ran after it had closed.

Checks after the fix: build BUILD SUCCEEDED; saltests 662,072 checks, 0 failed; encoding guard
TOTAL 0; probe **PASS 32, FAIL 0** (row SUBSTBIG added).

### Review 7 (independent agent, refute-first; HEAD c1f50577e; probe rows re-run 10 PASS)

- **MUST-1** (severity 5, speed): N folders each holding a path the Recycle Bin cannot take cost
  2N-1 operations (each batch stopped at the next such folder and handed the rest over again; step 3
  then retried each folder alone): 30 folders 59 operations 29 s, 60 folders 119 operations 73 s
  (the reviewer's emulation). Fixed: (a) a folder refused because of a path inside it (not refused
  itself) is never retried alone - `SetAsideInBatch` only for an item refused itself; (b) its tree is
  walked (links not followed, at most 20,000 entries): when walked whole and its deepest path is
  longer than the classic limit, that length becomes its volume's depth limit
  (`SalShDelDepthLimit` / `SalShDelDepthRefused`, saltests), and every pending folder of the batch
  holding a path at least that long is set aside without an operation (as the files' length
  shortcut of review 1). New probe row DEEPMANY (40 folders, each 20 small files + a 300-unit path):
  before (HEAD build) **FAIL** - the program busy when the probe gave up; after **PASS 7.5 s**.
  Limit: a folder refused for another reason than length (none known) but holding a long path would
  teach a limit - the other folders are then asked about, nothing lost.
- NOTE-2 (LongPathsEnabled = 0, the reviewer's driver without the manifest): a 600-unit file is
  recycled with the flag; 3,000 / 9,000 units come without it, the veto fires, nothing is destroyed -
  closes review 4's NOTE-2 in part.
- NOTE-3 the "up to ~290 units after a first recycle" of step 3 did not reproduce for the reviewer
  (275 units refused fresh and after a recycle): the code stays on the safe side either way (the
  shell decides each item; the shortcuts learn only from refusals) - the text of research.md and the
  code comments is a measurement of this machine, not a rule.
- NOTE-1, 4, 5, 6 (a long extension recycled with the flag; a folder holding a locked file - the
  whole operation aborted, all kept; masks mode 4.0 s per 100 files vs 3.8 s before; OneDrive parents
  with the reparse attribute get the unknown key - speed only): no change. NOTE-7: closing follows.

Checks after the fix: build BUILD SUCCEEDED; saltests 662,080 checks, 0 failed; encoding guard
TOTAL 0; probe **PASS 34, FAIL 0** (row DEEPMANY added).

### Maintainer instruction (2026-12-21, relayed by the session driving the batch)

Item 518 must be finished and closed: the limits of ten fix attempts / ten review rounds and the
"no progress" stop do not apply to it - fix and review until a round has no MUST finding, then close
and merge as the skill says. Converge by the standing finding rules (severity <= 5 fixed here with a
test; severity >= 6 outside the item's scope to Inbox, source `review:518`; a round with only
severity 1-3 findings closes the run, its findings to Inbox). Safety rules are not bent.

### Review 8 (independent agent, refute-first; HEAD 37e93c966)

- **MUST-1** (severity 7): the exception to decision 2 ("Explorer's depth needs a helper program to
  ship") rested on a false premise. `CLSID_FileOperation` has an AppID with an empty `DllSurrogate`
  (HKLM, Windows' own registration): created with `CLSCTX_LOCAL_SERVER` it runs in `dllhost.exe`,
  which is not long-path aware - like Explorer. The reviewer measured 300 and 1,000 units recycled
  out of process (in process: vetoed, set aside, offered for a permanent delete) and the veto
  working across the processes (5,000 units: kept, no UI).
  - Measured by the run before building it (hidden desktop; sources now `probe/oop_desktop.cpp`,
    `probe/oop_measure.cpp`, `probe/oop_bisect.ps1`):
    - the surrogate starts on the **caller's desktop** (its PEB `DesktopInfo` =
      `WinSta0\tc_probe_<pid>`; no window of it on `Default`) and ends with the caller - a probe never
      shows its windows on the maintainer's screen; no surrogate of this AppID was running before;
    - out of process the limit is **not a length but 30 separators**: bisection per folder-name length
      5 / 10 / 20 / 50 / 100 / 200 / 255 - recycled at 30 separators with 302, 536, 1,222, 2,375,
      4,674 and 5,928 units, refused at 31 separators (310 ... 4,682 units); in process every
      280-unit path is refused at any depth (8 to 45 separators). So "up to ~2,000 units" of the
      earlier measurement 8 was a property of its fixture (folders of ~70 letters), not the rule.
  - Fixed: a Recycle Bin run creates one `IFileOperation` with `CLSCTX_LOCAL_SERVER` first and holds
    it for the whole run (the surrogate starts once); every Recycle Bin operation is created out of
    process, in the program's own process only when the surrogate does not start (traced). Permanent
    deletes stay in process. The depth the run batches by and learns from refusals is measured in the
    unit of that process: separators out of process, UTF-16 units in it (`SalShDelPathDepth`,
    `SalShDelDepthKnownMax` = 30 / 259, `SalShDelChildDepth` for the tree walk; saltests). Phase 1
    takes every item within 30 separators (any length) into the per-volume batches; the volume rule,
    the size rule, the shallowest-file shortcut of phase 2 and `LearnDepth` use the same measure.
  - The spec's decision 2 is now plain `binding`; its clarification, assumption, plan and research R5
    are amended; the decision item `recycle-bin-as-deep-as-file-explorer-ship-a-helper-that-is`
    (created by this run, never on `main`) is removed as superseded.
  - Probe: the set-aside rows now use paths of 36 separators (folders of 10 letters, ~400 units -
    refused in either process); LONGMANY 30 files of 35 separators; DEEPMANY folders holding a path
    of 36 separators. New row **LONGOK**: a 300-unit file and a folder holding a 600-unit path of 8
    separators - both must be recycled without a question. `Serve2` serves the windows of the
    surrogates too (the system's progress and error windows are dllhost's now).
- **SHOULD-1** (severity 3): after an operation that stopped (aborted without a cancel, veto or
  skip), an item set aside only among others (`SetAsideInBatch`, never retried alone) was offered for
  a permanent delete as "Windows cannot move it". Now `SalShDelFinalState`: such an item ends
  `FAILED` (reported "not deleted", with the stop's reason), never asked about (saltests). The second
  half (LearnDepth assumes depth is the cause): learning happens only when the deepest path is beyond
  the known limit (30 separators / 259 units), where a refusal by depth is certain by the
  measurement above - recorded, no change.
- **SHOULD-2** (severity 3): the masks mode (worker, `SHDEL_SILENT`, one item, its own Retry / Skip /
  Skip all / Cancel box) also showed the system's "file in use" box - two questions for one file.
  Now `SHDEL_SILENT` adds `FOF_NOERRORUI`; the panel and the Find window keep the system's box. New
  probe row **MASKS-LOCKED** (a locked `l.txt`, masks mode): no system box, exactly one program box.
- NOTEs (a Cancel hides earlier set-asides - the spec's "a cancelled delete shows no error"; network
  panel deletes are permanent - older code outside the item, `fileswn8.cpp` `DRIVE_REMOTE`): no change.
- Incident while measuring: the first full probe run was started through `pwsh` directly; its child
  Windows PowerShell inherited `PSModulePath` and `Restore-Reg` failed at `Get-FileHash` after the
  `reg import`. The key was verified identical to the backup by hand (SHA-256 6E25CB47...5A5B6B both),
  the check files removed; the probe was re-run through `powershell -File tools\run_on_hidden_desktop.ps1`
  as before. No instance of the maintainer ran at any time.
- Found on the way (severity 2, fixed): the reason under a "not deleted" item (panel / Find report)
  and the masks mode's error box showed a shell copy-engine code as "System error 80270027, text
  description is not available" (the first MASKS-LOCKED run). `SalShDelErrorCode` maps the common
  copy-engine codes (sharing violation, access denied, path not found, too deep, disk full, ...) to
  their Win32 error, whose text the system has (saltests); now "(32) ... used by another process".

Checks after the fix: build BUILD SUCCEEDED; saltests 662,110 checks, 0 failed; encoding guard
TOTAL 0; probe **PASS 38, FAIL 0** (rows LONGOK and MASKS-LOCKED added; set-aside rows on paths of
36 separators; registry restored identical). Runs of the probe on the way: the first through `pwsh`
(registry incident above), the second FAIL 1 (MASKS-LOCKED: the program's box named no file in its
captured text - the check now counts the program's error boxes), the third FAIL 1 (the box's text is
recorded with escaped letters - the check now looks for the error number `(32)`), the fourth PASS 38.

Negative control (the build of 37e93c966 in a worktree under %TEMP%, its own build folder; rows
LONGOK and MASKS-LOCKED, `-Expect before`): **FAIL 2** - LONGOK: the folder holding the 600-unit path
(13 separators) set aside and offered for a permanent delete (`w=kept; asked True`); MASKS-LOCKED: the
system's own "file in use" box (Retry / Cancel) shown in the masks mode. On 70e215649 both PASS.

### Review 9 (independent agent, refute-first; HEAD 70e215649)

- **MUST-1** (severity 8): the out-of-process limit is not "30 separators" but **259 units of the
  path's short (8.3) form**. The reviewer (`%TEMP%\rv518r9\deep3.cpp`): on D: (makes no short names)
  two 120-letter folders, 6 separators, 263 units - refused out of process; on C: a path of 30
  separators with dotted folder names (short form 333) - refused; 2-letter folders at 31-50 separators
  (94-209 units) - recycled. Consequence: a file refused alone within "30 separators" counted as
  "the depth is not the cause" and `RunAlone` concluded its whole volume takes nothing - row
  `NOSHORT` of the reviewer (D:, a 267-unit file next to b c d.txt): HEAD offered all four for a
  permanent delete; 37e93c966 recycled all four. (The reviewer's fixture lived in `D:\Temp\tc518r9`,
  outside %TEMP%; the reviewer reports it and its Recycle Bin entries removed.)
  - Confirmed by the run (`probe/oop_sweep.ps1`, folders of 8 letters = no short names; the sweep's
    test prints the short form): short form 253 recycled, 262 refused; 200-letter folders at 3,000
    units (short form 181) recycled. The review 8 bisection's folders of 10 to 255 letters all had
    8-letter short names - 30 separators was simply where their short form passed 259 units.
  - Fixed: out of process the depth of an item is the units of its short form (`GetShortPathNameW`,
    the `\\?\` form for a long path; the path itself when it cannot be read - never less deep than it
    is); the tree walk adds each entry's short name (`cAlternateFileName`) when it has one
    (`SalShDelChildDepth`); the limit is 259 in both processes (`SalShDelDepthKnownMax`). The volume
    rule and the smallest-file probe learn only from an item whose PATH itself has at most 259 units:
    then the depth is no cause in either process and in either measure, even if a measure were wrong.
  - New probe row **NOSHORT** (C: under %TEMP%, the Find window): a file of 262 units made of 8.3
    names only - folders `qqqqqqqq.qqq` and `pppppppp`, `p`, the file `ffffffff.txt` (NTFS gives an
    8.3 name no short name: short form = path, 262; 25 separators) - and b c d.txt in another folder:
    the deep file kept and asked about, b c d in the Recycle Bin, not asked about. Its first fixture
    ended in a 19-letter file name, which got a short name (short form 251): the row recorded NOT
    DRIVEN, as it checks the short form before it runs; fixed to the names above. At HEAD (current
    sources): PASS (`deep file 262 units, short form 262, 25 separators: kept; others in the bin 3 of
    3; others asked about False`).
  - Negative control: row NOSHORT `-Expect before` on a build of 70e215649 (`%TEMP%\neg518r8`, its
    own build folder): **FAIL** - `others in the bin 0 of 3; others asked about True` (b c d.txt
    offered for a permanent delete with the deep file; the probe answered No).
  - Trap met (the negative control, not the product): the first 70e215649 build was an incremental
    build of the worktree that had been built at 37e93c966; it crashed in the Find window with an
    RTC "stack memory corruption" (cdb: `_RTC_CheckStackVars` <- `CFindDialog::OnDelete`). Cause:
    `finddlg2.obj` and `fileswn8.obj` were not recompiled after `salshdelete.h` changed (the class
    grew): MSBuild's file tracker does not record files under `%TEMP%`, so the worktree's tlog lists
    no header of the project (`CL.read.1.tlog`: 0 lines naming `SALSHDELETE.H`; the main tree's lists
    both headers for `finddlg2.cpp`, and its objects are all newer than the headers). A worktree
    under `%TEMP%` is built with `build.cmd rebuild` after every checkout; the crash is gone in the
    rebuilt tree (below).
  - Negative control repeated on the clean rebuild of 70e215649 (`build.cmd rebuild`): NOSHORT RUN
    **FAIL** as before (`others in the bin 0 of 3; others asked about True`), END PASS (no crash, no
    report) - the change of this round is what makes the row pass.
  - Docs: research R5, the spec's clarification and the plan say "short form"; the saltests of the
    separator measure are replaced.
- **SHOULD-1** (the probe could not catch MUST-1): row NOSHORT; the deep fixtures use folders of 8
  letters (no short names), so they are deep in both measures.
- **SHOULD-2** (a per-operation fallback to the own process kept the out-of-process measure):
  `LeaveSurrogate()` - the rest of the run is in process and measured so; every limit learnt so far is
  over 259 units of a short form, hence over 259 of the path - still true in process; the volume rule
  needs a classic path length anyway.
- NOTE: the surrogate's desktop, the veto across processes and the registry restore confirmed.
- Checks after round 9: `build.cmd` BUILD SUCCEEDED; saltests 662,100 checks, 0 failed; encoding guard
  TOTAL 0; full probe (`probe/result_after.txt`, 2026-12-21 09:35): **PASS 40, FAIL 0, NOT DRIVEN 0**
  (20 rows, RUN and END each), registry restored and identical (SHA-256), no fixture or Recycle Bin
  entry left.

### Review 10 (independent agent, refute-first; HEAD 32b353efe)

No MUST. Earlier MUST findings do not reproduce. Probe rows NOSHORT, LONGOK, CYR, SETASIDE-NO re-run on
the HEAD build: PASS 8, FAIL 0 (registry identical); saltests 662,100 / 0 failed; decisions 1-3
followed, decision 4 "not followed (procedure)" valid. Claims the reviewer tried to break and could
not: the `$I` record of an item recycled out of process keeps the long path (not the 8.3 form); a
249-unit path with a 645-unit short form is recycled in and out of process (the surrogate's rule is
"path or short form within 259" - `ItemDepth`'s minimum and the classic-length guard of the volume rule
hold); the masks mode is not slowed by the surrogate (35.8 vs 31.6 ms per file).

- **SHOULD-1** (severity 3, speed): `ItemDepth` reads the short form (`GetShortPathNameW` twice) of
  every pending item, also of a path within 259 units - 0.19 ms per item locally, 1.7 ms through
  `\\localhost\C$` (5,000 items 8.4 s) before the progress window appears.
- **NOTE-1** (severity 2): the folder walk adds short names from a top that is the minimum of the two
  measures; where short names are longer than names the walk can exceed both - a folder Windows would
  recycle could be asked about (default No; nothing lost).
- **NOTE-2** (severity 1, probe only, not measured): a surrogate already running on the Default desktop
  might be reused by the probe and show its boxes on the real screen.

A round with only severity 1-3 findings closes the run (maintainer's instruction of 2026-12-21 and the
standing rule): not fixed here, recorded in Inbox - `recycle-bin-delete-reads-the-short-form-of-every-item-before`
(SHOULD-1 and NOTE-1) and `recycle-bin-probe-of-518-runs-while-a-file-operation` (NOTE-2). The reviewer's
fixtures were under `%TEMP%\tc518r10` and its Recycle Bin entries purged by original path (322 of its
own); `git status` clean after the review.

