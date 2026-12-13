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
