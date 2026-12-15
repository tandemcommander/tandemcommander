# Fix log - 495-session-ipc-trust

Backlog item `session-ipc-objects-trust-any-writer-process-list-copy-hook`. Maintainer decisions: none.

## Measurement before (ab6b8830, Debug x64, Medium IL, the run's user as the hostile writer)

Probe `probe/ipcsquat_probe.ps1 -Naming old` on the hidden desktop (`tools/run_on_hidden_desktop.ps1`).
Results: `probe/result_before.txt` (all rows; COUNTSTART errored on a probe bug - a PowerShell
`[uint64]0xFFFFFFFF` literal is -1 - and COUNTTASKS / SQUATLOW / BREAKCTL missed the crash box
written in Czech), `probe/result_before_rows2.txt` (those four rows again after the probe fix).

| Row | Before | What it showed |
|---|---|---|
| DESC | FAIL | the four process-list objects: `O:<user>D:(D;;WDWO;;;WD)(A;;<all>;;;WD)`, no label; the three copy-hook objects exist without a shell extension |
| COUNTSTART | FAIL | count 0xFFFFFFFF in a running copy's list: the next start shows the crash report |
| COUNTTASKS | FAIL | count 600: the Tasks dialog crashes the running copy (crash report) |
| SMALL | FAIL | pre-created 4 KB section claiming 200 items: the start crashes |
| SQUATLOW | FAIL | objects pre-created with a Low label: the program uses them; BREAK through them breaks it |
| HOLD | FAIL | copy-hook mutex held: no main window in 40 s |
| PASTE | FAIL | forged paste event: the main window does not answer WM_NULL within 1.5 s |
| BREAKCTL | PASS (control) | same user + level through the program's own objects: the copy breaks - the writer works |
| ACTIVATE | PASS (control) | `-o` hands the second start to the running copy (title prefix taken) |

Not drivable in the run: an elevated copy (Medium IL, no UAC prompt); another account (no second
account) - the owner branch of the trust rule is covered by saltests only (analyze finding C1).

## Analyze

One pass: 0 CRITICAL, 0 HIGH; C1 (MEDIUM, above) and C2 (LOW: the elevated case is a person check)
accepted.

## Work

Pure rules in `src/common/salipcobj.h` (C-compatible, no CRT - the shell extension links none):
the scoped name `<base>_<SID>_<RID hex>`, the descriptor text, the count bound, the view rule, the
trust rule (owner = user or token default owner, label not below own RID, no label = Medium) and
the text terminator. saltests `ipcobj495_tests.inc` (60 checks).

- `src/salamdr6.cpp` / `salamand.h`: `CreateAccessableSecurityAttributes` (Everyone GENERIC_ALL,
  no label) removed; `SalIpcObjectName`, `SalIpcCreateAttributes` (`D:P(A;;GA;;;<sid>)(A;;GA;;;SY)
  S:(ML;;NWNRNX;;;S-1-16-<rid>)`), `SalIpcFoundObjectTrusted` (owner + label of a found object),
  `SalIpcViewTrusted` (VirtualQuery region >= structure). Identity read once per process.
- `src/tasklist.cpp` / `.h`: `OpenProcessList` / `CloseProcessList`: scoped names, the descriptor,
  every found object checked, the view checked, the memory initialised only by its creator; any
  failure closes everything (the copy then runs alone: `OK` FALSE, the first-instance mark is
  decided before and independently). Every count read once and bounded (`Init`, `GetItems`,
  `SetProcessState`, `FireEvent`, `ActivateRunningInstance`, `RemoveKilledItems`, destructor). The
  control thread copies the list and terminates the four texts; its wait set is rebuilt on a
  process-local re-arm event (the paste event now appears later, in `InitSalShLib`); the paste
  branch takes the copy-hook mutex with the bound.
- `src/salshlib.cpp` / `.h`: `InitSalShLib` creates the three copy-hook objects with scoped names
  and the descriptor, checks found ones and the view, waits on the mutex at most 5 s
  (`SalShExtLockSharedMem`), creates the paste event and re-arms the control thread; a failure
  releases everything.
- `src/salamdr1.cpp`: `InitSalShLib` only after the shell-extension registration and only when
  `SalShExtRegistered` (nothing opens the objects otherwise).
- Bounded copy-hook waits (timeout = the step is skipped, the mutex released only when taken):
  `salshlib.cpp` (2), `fileswn9.cpp` (ClipboardPaste), `mainwnd3.cpp` (TRYRELDATA, PASTE and the
  re-lock in its loop), `shellib.cpp` (2 drop paths), `shellsup.cpp` (drag start, drop result,
  drag cancel, clipboard copy).
- `src/shellext/copyhook.c`: opens the scoped names of its own process's class (token user SID via
  `ConvertSidToStringSidA`, integrity RID), checks owner and label of each object
  (`GetSecurityInfo`), the view size, and waits at most 5 s (a failed re-lock in the paste loop
  leaves the loop; the mutex is released only when taken). `shellext.c`: `GetLengthSid(*psidEveryone)`.
- `src/cfgimport.cpp`: `CfgImpOtherInstanceRuns` fails closed when the list is not available
  (`CTaskList::IsListAvailable`) and, since the list now holds only one class, also looks for a
  process of this session with this program's image path (one of the same file name that cannot
  be asked counts as running).
- `tools/salbreak/tasklist.cpp`: scoped names of its own class, view check, bounded counts, the
  mutex released also on a failed `Init`; `salbreak.cpp`: the same `GetLengthSid` slip in its
  unused helper.

## Checks

| Check | Result |
|---|---|
| `python tools/check_encoding.py --strict` | `TOTAL: 0 finding(s)` |
| `.\build.cmd` (Debug x64) | `BUILD SUCCEEDED`; first attempt failed: the handle checker (`HANDLES_Q`) has no `CreateMutexW` / `CreateFileMappingW` - those two handles use `NOHANDLES` (create and close) |
| saltests | `saltests: 659474 checks, 0 failed` |
| shell extension (not in the normal build): MSBuild `salextx64` Release x64, `salextx86` Release Win32 into `%TEMP%` | both compile and link without a warning; only their post-build copy into a missing `Debug_x86\utils` failed (the project's own step) |
| `tools/salbreak/salbreak.vcxproj` Release Win32 | exit 0, no warning; the linker writes `tools/salbreak/Release/salbreak.exe` (ignored folder) regardless of `OutDir` - the local tool there is now the new one |
| negative control (out of tree: `%TEMP%\tcipc_scratch\neg`, the .inc with a copy of the header) | good: 60 checks, 0 failed; count bound removed: 5 failed; view rule `TRUE`: 4 failed |
| probe `-Naming new` (hidden desktop) | **9 PASS, 0 FAIL** (`probe/result_after.txt`); registry restored, SHA-256 identical |

After (`result_after.txt`): DESC shows `O:<user>D:P(A;;..;;;<user>)(A;;..;;;SY)S:AI(ML;;NWNRNX;;;ME)`
on all four process-list objects and no copy-hook objects (the Debug tree has no `utils\salext*.dll`,
so the extension is not registered); COUNTSTART / COUNTTASKS / SMALL / SQUATLOW / HOLD / PASTE pass;
the controls BREAKCTL and ACTIVATE still pass (the copies of one class still talk).

Limits of the probe: HOLD and PASTE pass partly because without a registered extension the
copy-hook objects are not made at all; the bounded wait of a registered copy is covered by reading
and by the shell-extension build, not driven. An elevated copy and another account are not
drivable in the run (Medium IL, one account) - a person check on the release checklist.

## Findings fixed on the way (severity 5 or less)

- The destructor of `CTaskList` treated a failed wait (`WAIT_FAILED`) as taken and released a
  mutex it did not hold - now only `WAIT_OBJECT_0` / `WAIT_ABANDONED` (severity 2).
- `GetItems` returned the count read after the copy; a writer could change it between - now read
  once, bounded, and used for both (part of the fix).
- `RemoveKilledItems` in `Init` did nothing (it tested `OK`, still FALSE there) - now it tests the
  mapped list (severity 2).
- `CreateAccessableSecurityAttributes` in the shell extension (log build only) and salbreak sized
  the ACL with `GetLengthSid(PSID*)` - now the SID (severity 1).
- salbreak's `Init` returned with the process-list mutex still taken on any failure after the wait
  - now released (severity 3).

## Review

Review 1 (refute-first agent, HEAD dd12ef55): **no MUST**. It re-ran build (BUILD SUCCEEDED),
saltests (659,474 / 0), the encoding guard and `check_portable_regsites.py` (pass), the probe
`-Naming new` on the hidden desktop (9 / 9 PASS; its registry hash step failed in its shell, the
restore was checked by hand: SHA-256 equal to the backup). It drove the **Low integrity case** the
run could not: with a Low impersonation token the list memory (read and write), the mutex and both
events were refused with error 5, a Medium open succeeded; control - a Low token opens an unlabelled
object. Negative controls of the rules from a header copy: trust ignoring the label 4 failed, SID
text letting `)` through 2 failed. Decisions: none on the item.

- SHOULD 1 (severity about 3): the settings import's check of another copy counts a copy of another
  class only by the same full path - a copy from another folder or of 0.6.0 and older is missed.
- NOTE 1: COUNTSTART would pass if the second copy refused the list and ran alone.
- NOTE 2: HOLD and PASTE pass because the copy-hook objects are not made without a registered
  extension (already recorded above).
- NOTE 3: self-break paths hang (`while (1) Sleep`) without a report when the list is not available.
- NOTE 4: `tools/salbreak` opens the scoped objects without the owner / label check.
- NOTE 5: T017 open (closing) - done in step 8.

Only findings of severity 1-3: by the maintainer's rule (a review round with only severity 1-3
findings is not fixed further) they went to the Inbox - SHOULD 1 as
`settings-import-misses-a-running-copy-from-another-folder`, NOTE 3 as
`a-self-break-hangs-without-a-report-when-the-process-list-is`, NOTE 1 + NOTE 4 as
`ipc-probe-countstart-does-not-prove-the-count-bound-salbreak`. Sketches of the first two fixes were
written after the review and reverted (the tree is the reviewed dd12ef55 code); NOTE 2 is the
release-checklist line.
