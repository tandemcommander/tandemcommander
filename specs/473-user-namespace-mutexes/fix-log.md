# Fix log - 473-user-namespace-mutexes

Backlog item `global-mutex-squatting-hangs-start-on-shared-hosts`. Maintainer decisions: none.

## Measurement before (HEAD cae5f3ca, Debug x64)

Probe `probe/mutexsquat_probe.ps1` on the hidden desktop (the probe process creates the old
`Global\...` names itself, as another user of the host would):

```text
powershell -File tools\run_on_hidden_desktop.ps1 -WaitSeconds 900 -Log <scratch>\result_before.log -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File <scratch>\mutexsquat_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Repo D:\Projects\tandemcommander -Label before -OutFile <scratch>\result_before.txt"
```

Result (`probe/result_before.txt`):

| Row | Before |
|---|---|
| NSFOREIGN | PASS - a namespace with another user's SID / LocalService is refused (5), own SID created: the design premise holds |
| CTL | main window shown; FAIL only because the namespace does not exist yet (expected before) |
| LOADSAVE | FAIL - `Global\TandemCommanderLoadSaveRegistry_<SID>` held: no main window in 40 s (the defect) |
| FIRSTCTL | PASS - a leftover `%TEMP%\SALF473A.tmp` gives the TEMP clean-up question |
| FIRST | FAIL - `Global\TandemCommanderFirstInstance_<SID>` exists: no question (not counted as first) |
| LEGACYCTL | PASS - fresh profile, normal close: saved to `Settings` |
| LEGACY | FAIL - `Global\TandemCommanderLegacyCfgSession_<SID>` exists: saved to `0.1`, not `Settings` |
| TIMEOUT | FAIL - no lock box (the old code does not use the namespace; negative control of the new row) |

The first run of FIRSTCTL / FIRST failed in the probe itself (a `[bool]$Plant` parameter shadowed
the folder variable); fixed (`$PlantDir`) and the probe now answers boxes by button ids and never
presses Abort (on the TEMP question it deletes folders). Second run: FIRSTCTL PASS, FIRST FAIL.

The probe refuses to run while a `tandemcommander.exe` runs (it would hold that copy's lock).

## Design

See plan.md / research.md / contracts/user-namespace.md.

## Implementation notes

Consumers enumerated (fix protocol): `LOADSAVE_REGISTRY_MUTEX_NAME` / `FIRST_SALAMANDER_MUTEX_NAME`
are used only in `src/tasklist.cpp` and `src/dialogs4.cpp` (`tools/salbreak/tasklist.cpp` declares
copies it never uses); `TandemCommanderLegacyCfgSession` only in `src/mainwnd2.cpp`;
`CLoadSaveToRegistryMutex::Enter` / `Leave` have ~60 callers (`mainwnd2/3.cpp`, `plugins1.cpp`,
`salamdr1/2.cpp`, `cfgimport.cpp`, `portstore.cpp` - the portable store's worker thread);
`IsInitialized` stays `Mutex != NULL`. `CSalamanderGeneral::IsFirstInstance3OrLater` (plug-in
API) keeps its meaning. `CreateAccessableSecurityAttributes` is still used by the session-local
process list and the copy-hook objects (not in scope: their names live in the session's namespace).

- `src/common/salcfglock.h` (pure): namespace constants, `SalUserNsObjectNameW` (never cuts,
  refuses non-ASCII bases), the per-thread state and the wait / ask / leave decisions;
  `src/saltests/cfglock473_tests.inc` (`TestCfgLock473`).
- `src/salamdr6.cpp`: `SalUserNamespaceOpen` / `SalUserCreateMutex` / `SalUserOpenMutex` -
  boundary `TandemCommanderUser` + user SID, alias `TandemCommander`, descriptor
  `D:P(A;;GA;;;<SID>)(A;;GA;;;SY)` for the namespace and every object, once per process
  (`InitOnceExecuteOnce`), handle kept, create / open retry (5 rounds); fallback `Local\<base>` with
  the same descriptor; Debug-only seam `TC_PROBE_NO_USERNS=1`.
- `src/dialogs4.cpp`: `CLoadSaveToRegistryMutex` - object from `SalUserCreateMutex`; `Enter` keeps
  a thread-local depth (nested entries and entries while the thread shows the box never wait),
  the outermost waits 20 s, then `MessageBoxW` Retry / Cancel (no owner, task-modal, topmost; the
  built-in English text before the language module, else `IDS_CFGLOCK_TIMEOUT`); Cancel = enter
  unowned and degrade (1 s silent waits until the lock is obtained); `UnattendedClose` = no box,
  wait again; `Leave` releases only at the outermost leave of an owning thread. The old code
  released the OS-recursive mutex per Leave; the new one never waits on a mutex it owns.
- `src/tasklist.cpp`: first-instance mark via `SalUserCreateMutex`; first = created in the namespace
  (not existed); outside the namespace -> not first (handle closed).
- `src/mainwnd2.cpp`: legacy-session mark via `SalUserCreateMutex` / `SalUserOpenMutex`; "exists but
  cannot be opened" stays fail-closed.
- `IDS_CFGLOCK_TIMEOUT` = 13761 (free slot of the bundle 13760-13775, rule 084).

Checks after the implementation: `.\build.cmd` BUILD SUCCEEDED; saltests `657983 checks, 0 failed`;
`python tools/check_encoding.py --strict` `TOTAL: 0 finding(s)`.

## Measurement after (Debug x64 of the branch)

```text
powershell -NoProfile -File tools\run_on_hidden_desktop.ps1 -WaitSeconds 1200 -Log specs\473-user-namespace-mutexes\probe\result_after.log -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\473-user-namespace-mutexes\probe\mutexsquat_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label after -OutFile specs\473-user-namespace-mutexes\probe\result_after.txt"
```

`probe/result_after.txt`: **PASS 10, FAIL 0** (before: 6 FAIL of the 8 rows then present); registry
restored, identical SHA-256.

| Row | After |
|---|---|
| NSFOREIGN | PASS (refused 5 / refused 5 / created) |
| CTL | PASS - main window 0.4 s; the namespace holds `TandemCommanderLoadSaveRegistry` and `TandemCommanderFirstInstance` while the program runs |
| LOADSAVE | PASS - old global lock name held: main window after 0.4 s, no box |
| FIRSTCTL / FIRST | PASS / PASS - the TEMP question appears with and without the faked global mark (answered No) |
| LEGACYCTL / LEGACY | PASS / PASS - saved to `Settings`, `0.1` not written |
| TIMEOUT | PASS - lock held in the namespace by the probe: one box at 21 s, Cancel, main window at 26.4 s (the later reads of the start wait 1 s each, silently), no second box |
| TIMEOUTRETRY (new) | PASS - one box at 21 s, Retry, the holder lets go: main window at 22.1 s |
| FALLBACK (new) | PASS - seam `TC_PROBE_NO_USERNS=1`, old global lock name held: main window 0.5 s, no TEMP question (fail closed), no box, saved to `Settings` |

The rows TIMEOUT and FALLBACK are the negative controls of the new design: TIMEOUT failed before
(the old code ignores the namespace), FALLBACK shows the Local\ fallback does not touch the global
name either.

## Translations (stop-rules §2.13)

- Entries (step 0): new `IDS_CFGLOCK_TIMEOUT` (13761) in module `salamand`; nothing changed.
- `.\build.cmd`; `src\vcxproj\build_langs.cmd --export-templates --module salamand` (template holds
  `13761,0,...`).
- Dry run: 1 unique gap per language (8 languages), ~315 chars each; no leftover
  `english_fallback` rows were sent beyond it.
- Merge `--formality prefer_more --budget 7040`: DeepL characters sent 2,744; validation failures 0;
  re-laid-out controls 0 (the diff holds only the new row and the template header's version line in
  each `.slt`, the new `STRINGTABLE:137:13761: machine` in each `.origin`).
- Read-back of the 8 texts: formal register everywhere (Sie / vous / u / usted / Ön-forms), one
  `%d` each, Retry / Cancel named as the system buttons of each language; no pins needed.
- `python -m translate.slt --verify`: 306 files, round-trip byte-exact.
- `.\build.cmd full`: BUILD SUCCEEDED.

## Owed to a person (release checklist)

- Two sessions of one user on an RDS host (or console + RDP): with a copy running in session 1,
  a copy started in session 2 gets no TEMP clean-up question and both save settings without a
  lock box (the namespace is shared across sessions - research R2).
- An elevated ("Run as administrator") and a normal copy of the same user running together: no
  lock box, both start (research R5).
- A second user on the same host cannot affect the start (the probe stood in for the other user).

## Review

### Review 1 (independent agent, refute-first) - no MUST

Re-ran the probe (PASS 10 / FAIL 0, registry identical), saltests, the encoding guard and
`check_portable_regsites.py`; three negative controls of its own (each object held where the new
code looks for it: no TEMP question; saved to `0.1`; with the seam and `Local\` held the box
appears) and a namespace lifetime check (A creates, B opens, A exits, C still finds it; after all
end a new start creates it fresh).

- **S1** (severity 3-4, fixed here): after *Cancel* the degraded state is per process, so threads
  of the same process were no longer serialized - the portable store's worker (`portstore.cpp`
  `Persist`) and the main thread's `SaveConfig` could run together (review A3 of 428), and the
  worker waiting 20 s on its own main thread would show a box naming "another running Tandem
  Commander". Fix: `dialogs4.cpp` takes a process-local recursive critical section from every
  `Enter()` to its `Leave()` before the kernel mutex - threads of one process are serialized as
  before in every case, and only another process can make a thread wait on the kernel mutex (so
  the box is true). Test: the probe's TIMEOUT / TIMEOUTRETRY rows re-run (no deadlock of the box
  with the new lock); the serialization itself is structural (one lock around every entry) and
  cannot be driven without a portable copy, a hung second copy and exact timing - left to the next
  review.
- **S2** (recorded, not changed): an older version running at the same time does not see the new
  copy's first-instance and legacy marks (and the other way round) - a new copy next to a running
  0.4-0.6 portable copy may offer to delete that copy's disk-cache folders (only on Yes); a 0.2-0.6
  copy on the `0.1` root in another session is not seen by a new start's move. Spec *Edge cases*
  and the changelog entry name it. Taking the old global names too would restore the squatting the
  item removes (the item places all three objects in the namespace: answered by the item, stop-rules
  §1 step 2).
- **N1**: changelog and FEATURE-HISTORY - added at closing (step 8).
- **N2**: one copy on the fallback and another in the namespace do not lock each other out - spec
  *Edge cases*; only an API failure leads there.
- **N3**: *Cancel* while the other copy is in the middle of a save leads to the existing
  "Save In Progress" / damaged-configuration handling - spec *Edge cases*; the box already says
  changes may be lost; no text change (it would cost a second translation round for no new choice).
- **N4**: a box already open when an unattended close arrives stays open - spec *Edge cases*; the
  close waits for it as for any modal box of the program (features 080 / 088 answer the close at
  the question; the lock box is not such a question).

Probe re-run after the S1 fix (`probe/result_after_review1.txt`): PASS 10, FAIL 0; build, saltests (657983 checks, 0 failed) and the encoding guard green.

### Review 2 (independent agent, refute-first) - no MUST

Re-ran the probe on the build with the S1 fix (PASS 10 / FAIL 0, registry identical), saltests,
the encoding guard, `check_portable_regsites.py` (52 sites); checked every `Enter` / `Leave` caller
for the new critical section (lock order CfgLockCS -> kernel mutex -> PersistCS -> StoreMutex; no
code takes PersistCS / StoreMutex and then enters; the unpaired `Leave()` of WM_ENDSESSION returns
before `LeaveCriticalSection`); its own control: a namespace created at medium integrity is found
and its mutex opened by a low-integrity child of the same user (integrity is not part of the lookup -
supports research R5, the elevated case stays a person check). Review 1's record is accurate.

- **S1** (fixed here, a data-safety finding): after *Cancel* the start's root search
  (`FindLatestConfiguration`, `mainwnd2.cpp`) found the holder's `Save In Progress` mark and treated
  it as an interrupted save - with a critical-shutdown backup it renamed the configuration to
  `.corrupted` silently, without one it offered *Remove Configuration*. Reproduced with the new probe
  row SAVING on the build before the fix (`probe/result_saving_before.txt`: lock box, then the
  damaged-configuration box with *Remove Configuration* / *Exit*; the probe answers Exit). Fix: a
  pure rule `SalCfgLockSaveMarkMeansDamaged` / `SalCfgLockSkippedByThread` (`salcfglock.h`, 8 new
  saltests checks) and `CLoadSaveToRegistryMutex::SkippedByThisThread()`; when this thread entered
  without the lock, the mark is the holder's running save: the configuration is loaded as it is, never
  renamed or offered for removal (`SaveConfig` itself refuses to save while the mark is there, so
  this copy never saves over the running save). The language lookup of older roots only skips a
  marked configuration. *(Corrected in review 3: `GetUpgradeInfo` does change something - with an
  `AutoImportConfig` value and the mark it cleared the configuration; see Review 3, N1.)*
- **N1** (recorded): a thread that ends inside a section (only a forced `TerminateThread` of a
  plug-in thread inside `CallLoadOrSaveConfiguration` could) now blocks the other threads of the
  process for good - a critical section has no `WAIT_ABANDONED`; spec *Edge cases*.
- **N2** (recorded): without the user's SID (token query failure) no inter-process lock exists at all
  (the old code fell back to a session-local name); fails toward no hang; spec *Edge cases*.
- **N3** (accepted): messages are dispatched on the waiting thread while the box is open; re-entrant
  reads run without the lock by design (FR-005); the registry error boxes inside `SaveConfig` already
  pumped messages before 473.
- **N4** (accepted): an unattended close still waits without a bound (FR-006, as before).
- **N5** (accepted): a low-integrity process of the same user can hold the lock; a hold ends in the
  20 s box now, not a hang.

Probe after the review 2 fix (`probe/result_after_review2.txt`): PASS 11, FAIL 0 (SAVING: lock box, Cancel, no damaged-configuration box, main window at 27.5 s, the configuration kept and not renamed); saltests 657991 checks, 0 failed; encoding guard 0.

### Review 3 (independent agent, refute-first) - one MUST, fixed

Reviews 1 and 2 had no MUST finding, so this is the first review that rejected the fix: by
stop-rules §3 #3 ("rejects the fix (MUST findings) three times") and SKILL step 7 ("a third
review with MUST findings, or a second one that repeats a MUST finding of the first") the run fixes it
and has a fourth review check the fix - the three reviews do not hold three rejections, and none repeats
an earlier MUST.

- **M1** (fixed here, data safety): after *Cancel* the configuration the lock holder is still saving
  is loaded as it is (review 2's fix), but `SaveConfig` clears whole sections before it writes them
  again - so a section the holder had cleared and not yet rewritten is read empty, and this copy's
  later save (on exit, or *Save Configuration*) wrote it back empty over the holder's complete save.
  The reviewer's reproduction (`%TEMP%\rev473\drop_probe.ps1`, row SAVEDROP, kept as
  `probe/result_savedrop_before.txt`): user menu items 1 before, 1 after the holder finished, **0**
  after this copy's save on exit. The plug-ins' saves (`CPluginData::CallLoadOrSaveConfiguration`,
  `CPluginData::Unload`) had the same gate as `SaveConfig` (only the mark) and so the same hole.
  Fix - a session that read the configuration without the lock never writes it back:
  - pure rules `SalCfgReadMakesSessionReadOnly` / `SalCfgSessionMaySave` (`salcfglock.h`, 9 new
    saltests checks: a later read with the lock never clears the flag; without an inter-process lock
    at all the old behaviour stays);
  - `CLoadSaveToRegistryMutex::NoteRead()` after `Enter()` in every section that reads the
    configuration for the session: `GetUpgradeInfo`, `FindLatestConfiguration`, `LoadConfig`, the
    plug-ins' loads (`CPluginData::InitDLL`, `CallLoadOrSaveConfiguration(load)`); a read made in a
    section entered without the lock sets the process flag `CfgSessionReadOnly` (`mainwnd2.cpp`,
    set once, never cleared);
  - `SaveConfig` and both plug-in saves refuse while the flag is set (as for a marked configuration;
    no mark is set, none removed), `GetUpgradeInfo` does not delete its `AutoImportConfig` value;
  - the user is told once, when the main window is free (`WM_USER_CFGREADONLY`, `IDT_CFGREADONLY`,
    the pattern of feature 343's notice): new string `IDS_CFGREADONLY` (13762) - "Tandem Commander read
    the settings while another running Tandem Commander of your account was reading or saving them, so
    they may be incomplete. Changes to the settings made in this copy will not be saved. Close it and
    start Tandem Commander again when the other copy has finished or has been closed." The lock box's
    *Cancel* line (13761, and its built-in English copy in `dialogs4.cpp`) now says the same: "Settings
    read this way will not be saved by this copy until it is restarted; settings saved this way may
    overwrite changes made in the other copy."
  - Why not narrower (only when the mark is seen): the holder can start and finish a whole save while
    this copy reads without the lock, leaving no mark to see; a session that read without the lock
    cannot know its read was whole. A *Cancel* in a save that this copy starts later (it read with the
    lock) still saves - the risk the box names.
- **S1** (fixed by M1's fix): the skipped save was silent - now the notice tells the user once.
- **N1** (fixed here; the record of review 2 corrected): `GetUpgradeInfo` with an `AutoImportConfig`
  value in the root and the holder's mark cleared the configuration (`ClearKey`) as damaged. Now, when
  its section entered without the lock, the mark is the holder's running save: nothing is cleared and
  nothing imported over it (`*autoImportConfig = FALSE`; the session is read-only anyway).
- **N2** (accepted): a translation without `%d` would show the raw text - the merge validates that the
  placeholders match (0 validation failures, one `%d` in each of the 8 texts, read back).
- Left as it is (note): `MigrateConfigurationRoot` (feature 343) can still copy the 0.1 root after
  *Cancel*; it runs only while `...\Settings` does not exist, so no copy of this version can be saving
  it then.

Translations after review 3 (stop-rules §2.13): entries - changed `IDS_CFGLOCK_TIMEOUT` (13761), new
`IDS_CFGREADONLY` (13762). `build.cmd`; `build_langs.cmd --export-templates --module salamand`;
`STRINGTABLE:137:13761` set to `english_fallback` in the 8 `.origin` files; dry run 2 unique gaps per
language, ~675 chars each; merge `--formality prefer_more --budget 12800`: DeepL characters 5,736,
validation failures 0; read back: formal register in all 8 (Sie / vous / u / usted / Ön- and
Vy-forms), one `%d` in 13761, none in 13762; no pins; `translate.slt --verify` 306 files byte-exact;
`build.cmd full` BUILD SUCCEEDED.

Probe after the review 3 fix (`probe/result_after_review3.txt`, new rows SAVEDROPCTL and SAVEDROP):
PASS 13, FAIL 0, registry restored and identical. SAVEDROP: lock box, Cancel, the holder's save
finishes, this copy closed normally - user menu items 1 / 1 / **1** (before the fix 1 / 1 / 0,
`probe/result_savedrop_before.txt`), the notice shown (in Czech: the program's language at that
point), no "Save In Progress" mark left. A first run of the new rows failed only on the probe's own
check (it looked for the English notice text; the program showed the Czech one) - the match now
accepts both. saltests 658000 checks, 0 failed; encoding guard 0; `build.cmd` and `build.cmd full`
BUILD SUCCEEDED.

### Review 4 (independent agent, refute-first) - no MUST

Went through all 25 `Enter()` sites: every read that feeds a save calls `NoteRead()`; the reads
without it (language, splash / theme, `CheckOnlyOneInstance`) read only scalar values of the
`Configuration` key, which `SaveConfig` overwrites but never clears; `SaveConfig` writes nothing before
its gate; nested sections inside an owned one keep `Owned`; without a mutex the session is never
read-only. A normal session cannot become read-only (only a `WAIT_FAILED` or a read made inside the
lock box - which really is without the lock). saltests 658000 / 0, encoding guard 0,
`check_portable_regsites.py` OK (52 sites); the probe record of review 3 discriminates (SAVEDROP
before 1/1/0, after 1/1/1; CTL, LEGACYCTL, FALLBACK still save).

- **S1** (fixed here; unreachable in the shipped product - only the legacy `src/setup` writes
  `AutoImportConfig`): a read-only session could still delete the source of an auto-imported
  configuration (`DeleteOldConfigurations`) and, after *Overwrite Existing Configuration*, clear
  `Settings` (`GetUpgradeInfo`) - with nothing saved, both copies gone. Now `DeleteOldConfigurations`
  returns at once in a read-only session (the next start decides again) and `GetUpgradeInfo`'s
  `ClearKey` runs only in a session that may save.
- **S2** (fixed here): *Options > Import settings* in a read-only session wrote the plug-ins' groups
  and lost the core settings at exit while reporting success. `CCfgImpRun::Apply` now refuses with the
  notice's text (`IDS_CFGREADONLY`; the longest translation is 433 bytes, the dialog's buffer 500).
- **N1** (fixed here): a critical shutdown of a read-only session no longer deletes and recreates
  `<root>.backup.63A7CD13` (`mainwnd3.cpp`, `cfgOK` needs a session that may save).
- **N2** (fixed here): removing a plug-in in a read-only session no longer deletes its settings key
  (`plugins1.cpp`) - the plug-in list is not saved either, so the plug-in comes back with its settings.
- **N3** (accepted): *Save Configuration* in a read-only session is refused silently; the notice is
  shown once per session and says that nothing is saved.
- **N4** (accepted, as recorded in review 3): after *Cancel*, `MigrateConfigurationRoot`, a start-up
  `ImportConfiguration` (`-C`, the portable edition's pending import) and the backup clean-up of
  `FindLatestConfiguration` still write without the lock - each user-requested or needing implausible
  timing.
- **N5** (accepted): the process-local critical section has no timeout (as the old in-process wait);
  no caller sends a message to a thread blocked on it was found.

No new or changed UI strings (S2 reuses `IDS_CFGREADONLY`) - no translation refresh. Checks after the
fixes: `build.cmd` BUILD SUCCEEDED, saltests 658000 checks 0 failed, encoding guard 0,
`check_portable_regsites.py` OK (52).

Probe after the review 4 fixes (`probe/result_after_review4.txt`): PASS 13, FAIL 0, registry restored and identical.

### Review 5 (independent agent, refute-first) - no MUST; the run closes

Checked the four review-4 gates against the code: each is `SalCfgSessionMaySave(CfgSessionReadOnly)`
in front of the old test or at the function's start, so a normal session is unchanged; the critical
shutdown's `Enter` / `Leave` stay balanced (read-only: `cfgOK` FALSE, `Leave()` at once,
`SaveCfgInEndSession` never set, so the second `Leave()` is not reached); `DeleteOldConfigurations`
runs after every point that can make the start read-only; a removed plug-in comes back with its key.
saltests 658000 / 0. The reviewer drove *Options > Import settings* itself through the Debug seam
`TC_CFGIMPORT_AUTORUN` on the hidden desktop (rows of its own, registry restored and identical):
IMPCTL (normal session) PASS - applied, backup written, saved; IMPRO (lock held, Cancel) PASS -
`NOT APPLIED: <IDS_CFGREADONLY>`, nothing saved, the wizard shows the text and stays on its page.

All findings are severity 1-3 (maintainer rule: such a round ends the fixing; they go to the Inbox):
- **S1** (Inbox): the review-4 gates have no row of the feature's probe; the import refusal was driven
  by the reviewer's rows only, `DeleteOldConfigurations`, the critical-shutdown backup and the
  plug-in key were checked by reading the code, not by a run.
- **N1** (Inbox): a critical shutdown of a read-only session still enters the lock before deciding to
  do nothing - it can wait for the 20 s box while Windows ends the program after about 5 s (the old
  code waited without a bound).
- **N2** (accepted): the second `Enter()` of `GetUpgradeInfo` (after the upgrade question) has no
  `NoteRead()`; a Cancel there followed by the user's explicit *Overwrite Existing Configuration*
  clears without the lock - needs the legacy `AutoImportConfig` (only the old `src/setup` writes it).
- **N3** (Inbox): the import wizard refuses in a read-only session only at *Apply*, after all pages;
  an early check next to the other-instance test would be kinder.
- **N4** (done at closing): the CHANGELOG entry names the limit that 0.6.0 and older running
  together with this version share neither the lock nor the marks (plan row II).
- **N5** (noted for the merge): the refreshed `.slt` headers say `0.6.0 / 199` as the tree does.
