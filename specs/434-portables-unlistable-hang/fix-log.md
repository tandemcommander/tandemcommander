# Fix log - 434 A device folder that cannot be listed no longer hangs the program

Backlog item `portables-a-device-object-whose-properties-cannot-be-read` (source `measure:433`). Branch
`434-portables-unlistable-hang`, from `main` at `371826ed`. The item has no `## Decisions`.

## Measurement before (at `371826ed`)

- `.\build.cmd portable` -> `BUILD SUCCEEDED` (Debug portable edition).
- Hidden desktop: `tools\run_on_hidden_desktop.ps1 ... wpd433_probe.ps1 -Exe build\tandemcommander\Debug_x64_portable\tandemcommander.exe -Portable -Only LIST-FAIL -Label before`
  -> `LIST-FAIL END FAIL exit ended by the probe; alive True; WM_NULL False` (the main window never answered;
  `location: <no dialog>`); `REGISTRY CHECK PASS` (`probe/result_before.txt`).
- Reading: the only core caller of `ListCurrentPath` is `CFilesWindow::ChangeAndListPathOnFS`
  (`src/fileswn2.cpp`; `plugins1.cpp` is the wrapper). After a FALSE it calls `GetCurrentPath` and
  `ChangePath` with that path. `CFxPluginFSInterface::ChangePath` (`src/plugins/portables/fxfs.cpp`) walks
  only the parents (`GetEnumeratorForPath`) and accepts the same path again; `ListCurrentPath` enumerates
  the folder, `CWpdBaseContentEnumerator::MoveNext` (`wpdfscontentlevel.cpp`) ends with the `GetValues`
  failure (the simulated device: `E_FAIL` for `~failprops*`) -> FALSE again, forever.

## Incident of this run (recorded for the maintainer)

The first measurement was started by mistake with `-Portable` and the **normal** Debug tree
(`build\tandemcommander\Debug_x64\tandemcommander.exe`). The probe copies the given tree and treats the
copy as the portable edition; this copy was not portable, so it used the installed edition's key
`HKCU\Software\Tandem Commander`: its first start ran on the hidden desktop and saved its configuration
at the probe's WM_CLOSE. The probe's REGISTRY row reported the change (SHA-256 `224CFA94...` ->
`A94F49DC...`). In `-Portable` mode the probe takes no backup, so the earlier values cannot be restored.
What is known to have changed (export of the key after the run): `Settings\Left Panel` `Path`,
`Settings\Left Panel\Tabs\1` `Path`, `Settings\Right Panel` `Path`, `Settings\Right Panel\Tabs\0` `Path`
and `Settings\Default Directories` `C` now hold `C:\Users\...\Temp\tc433\first` (a folder the probe
deleted); other values the program saves at exit (window placement, histories) may have changed too.
Nothing else was written to the key; the run did not touch it again. Owed to the maintainer: check the
panel paths at the next start. Cause fixed on the way (below, *Findings fixed on the way*): the probe now
refuses `-Portable` with a tree that is not a portable build.

## Decisions

- The fix stays in the plug-in framework (`CFxPluginFSInterface`); the core loop is correct by the
  plug-in contract and shared by every FS plug-in (research R1).
- Pure rule `SalWpdAfterFailedListing` in `src/common/salwpdrules.h` with `saltests` checks.

## Accepted analyze finding

- LOW: the edge "the parent of the failing folder fails too" has no probe row; it is covered by the rule's
  checks (a same-path record shortens again) and the bound of the core's loop (one component per pass).

## Implementation

- `src/common/salwpdrules.h`: `SalWpdAfterFailedListing(haveRecord, samePath, canCut)` ->
  `swflChangeAsAsked` / `swflShorten` / `swflNoneAccessible`; `saltests` `TestWpdFailedListing434`
  (all 8 combinations).
- `src/plugins/portables/fxfs.*` (`CFxPluginFSInterface`): the record `m_failedListPath` /
  `m_failedListHr`. `ListCurrentPath` clears it at the start and records (copy of the current path, hr)
  when the enumerator cannot be had or the enumeration fails. `ChangePath` takes the record first (it
  serves that one call); for the same canonical path (`CFxPath::Equals`, the plug-in's own comparison) it
  shows the existing "Error Changing Directory" box once (the path and the device's error) and continues
  with the parent (`*pathWasCut` = TRUE when asked), or returns FALSE when nothing can be cut (the core
  then leaves the file system, its existing handling). Any other path: unchanged.
- The core is not changed.

## Findings fixed on the way (severity 5 or less, rule 11)

1. **A failed listing leaked its items and its data interface** (severity 4; reachable only now - before,
   the program hung and had to be killed). `spl_fs.h` (`ListCurrentPath`): after FALSE the core ignores
   `pluginData` and clears `dir` only for its own part; the framework left the `CFxItem`s it had added
   and the `CFxPluginFSDataInterface`. Measured: the first run of the new rows ended with 132 / 135
   "Detected memory leaks!" boxes of the Debug CRT at exit, the program did not exit within 30 s (END
   FAIL). Fix: on failure `dir->Clear(pluginData)`, `delete` the data interface, `pluginData = nullptr`.
   After: END PASS, exit 0x0, no box (`probe/result_after_rows.txt`).
2. **The probe's `-Portable` accepted a non-portable tree** (severity 4, probe tooling; the incident
   above). Fix: `-Portable` refuses (exit 97) a program whose folder is not `*_portable`. Measured:
   `-Portable -Exe build\tandemcommander\Debug_x64\tandemcommander.exe` -> `REFUSED: -Portable needs the
   portable edition ...`, exit 97, nothing started.

## Probe

`specs/433-portables-file-ops/probe/wpd433_probe.ps1` (feature 433's probe, extended):
- `LIST-FAIL` now runs by default and drives the opening: the panel at the storage, folder `F` (holding
  `~failprops.txt` and `ok.txt`) focused, Enter **posted** (a box inside a sent key would block the
  probe). Check: exactly one "Error Changing Directory" box naming `...\Internal storage\F`, the panel at
  the storage (Change Directory dialog field), END: the program answers WM_NULL and exits cleanly.
- `LIST-FAIL-REFRESH` (new): the panel in `F` listing fine, `~failprops.txt` created, `CM_LEFTREFRESH`
  (724) posted; same checks.

| Run | Build | Result |
|---|---|---|
| `probe/result_before.txt` | `main` (`371826ed`), old row | `LIST-FAIL END FAIL` (WM_NULL False) |
| `probe/result_negative.txt` | this branch with `main`'s `fxfs.cpp` / `fxfs.h` (negative control of the new rows) | 4 FAIL: both END WM_NULL False, both RUN 0 boxes / `<no dialog>` |
| `probe/result_after_rows.txt` | this branch | 5 PASS / 0 FAIL (2 rows x END/RUN + REGISTRY) |
| `probe/result_after.txt` | this branch, all rows (`-Portable`) | **93 PASS / 0 FAIL** (feature 433: 89 PASS; + LIST-FAIL and LIST-FAIL-REFRESH END/RUN); REGISTRY CHECK PASS; left running 0 |

## Checks

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- `.\build.cmd` -> `BUILD SUCCEEDED`; `.\build.cmd portable` -> `BUILD SUCCEEDED`.
- `saltests` -> `saltests: 287800 checks, 0 failed`.
- No UI string, menu or dialog changed: no `.slt` refresh (stop-rules §2.13 not triggered).

## Review

Review 1 (independent agent, refute-first): **no MUST, no SHOULD**. It re-ran the measurement on a fresh
build and a copy of the probe with four extra rows - 13 PASS / 0 FAIL (`probe/result_review.txt`):
`REV-NESTED` (F and the storage both unreadable, refresh: two boxes, the panel at `pd:\TC Fake Device`,
one level per pass), `REV-STARTUP` (started in the unreadable folder: the storage, no hang), `REV-CD3`
(path typed in Change Directory, mode 3: one box, the storage, no "file not found"), `REV-RECOVER` (the
folder fails once, the bad object removed, opened again: no box, F listed - the record is used once).
Its negative control (HEAD with the three leak-fix lines removed, own worktree and build folder):
`LIST-FAIL` END FAIL, 140 "Detected memory leaks!" boxes (`probe/result_review_negleak.txt`) - the probe
catches a missing leak fix. Callers enumerated: the core's only `ListCurrentPath` caller is
`ChangeAndListPathOnFS`, which always calls `ChangePath` next; no double free (`OpenedPDCounter` balanced).
NOTEs and what was done:
1. A nested failure shows one box per level (measured: two); an unplugged phone might show up to three
   before the device list (reasoning) - where it used to hang. Accepted (each box names a different
   folder; no new design inside this item).
2. The `saltests` rule is a truth table; `Equals` / `CutLastComponent` / the record's lifetime are covered
   by the probe rows (and the reviewer's four extra rows). Accepted.
3. The spec's edge case said a device's own root has nothing shorter; it is shortened to the device list,
   only the device list returns FALSE. Fixed (spec wording).
4. The probe stops at `Get-FileHash` when started with `powershell.exe` from a PowerShell 7 session
   (inherited module path); environment, not the feature. Accepted (the run's own runs were not affected).
5. Closing work owed (step 8) - done below.
After the review `git status --short` was empty (the reviewer edited nothing in the tree).
