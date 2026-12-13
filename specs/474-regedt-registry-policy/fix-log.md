# Fix log - 474 Registry Editor honours DisableRegistryTools

Backlog item `registry-editor-ignores-disableregistrytools`. No maintainer decisions.

## Measurement before (main 9d3629e9)

- `grep -rn DisableRegistryTools src --include=*.cpp --include=*.h --include=*.c` -> 0 sites; only
  `architecture/13-enterprise-readiness.md` §6.1 / §6.3 #5 mention it.
- `plugins.cfg`: `regedt=on` (shipped and loaded by default).
- Routes into the registry traced (none checks a policy):
  - the plug-in file system `REG:` - Change Drive menu (`ExecuteChangeDriveMenuItem` -> `ChangePanelPathToPluginFS`),
    typed path, history, hot path, a panel stored in the registry at start, Find's *Focus*
    (`PostFocusCommand` -> `MID_FOCUS`), all ending in `CPluginFSInterface::ChangePath` (fs2.cpp);
  - every FS operation afterwards (`ExecuteOnFS` -> `EditValue`, raw edit, `CreateDir`, `QuickRename`,
    `Delete`, `CopyOrMoveFromFS`, `ContextMenu` -> export of a key, `OpenFindDialog`, `OpenActiveFolder`);
  - plug-in menu commands enabled in every panel: Find (`MID_FIND`, a dialog thread scanning the
    registry, finddlg2.cpp) and Export (`MID_EXPORT` -> `ExportKey`, `reg.exe export` / `regedit /e`).
- Reproduction with the real policy is not possible in a run: a standard user cannot write the policy
  key and the real HKCU value would block the maintainer's own regedit. The before/after evidence is the
  probe through the Debug seam this feature adds, run against the build of `main` (seam absent = policy
  ignored) and the feature's build.
- Meaning of the values (web search, several sources and the ADMX of *Prevent access to registry editing
  tools*): 1 and 2 both stop regedit's window; they differ only in `regedit /s`. The plug-in is purely
  interactive -> both values refuse everything (research.md R1). The item's guess "2 = refuse edits and
  imports only" is not regedit's meaning; recorded in the spec's Clarifications.
- Negative-control build: the Debug build of the branch before any source change (= main) copied to
  `%TEMP%\tc474_old` (tandemcommander.exe 13:38, regedt.spl 10:39).

## Implementation

- `src/common/salregtoolspolicy.h` (new, header-only): `SalRegToolsPolicyValue` (REG_DWORD or 4-byte
  REG_BINARY = a policy number, anything else ignored), `SalRegToolsPolicyBlocks` (either hive non-zero),
  `SalRegToolsRetryOfTold` (one action, one message - see below).
- `src/saltests/regtools474_tests.inc` + `saltests.cpp`: `TestRegToolsPolicy474` (value forms, both
  hives, 0 / 1 / 2 / 0xFFFFFFFF, the retry window, 64-bit ticks; negative control: the "policy ignored"
  rule of main misses all 4 blocking cases).
- Plug-in: `RegistryToolsBlocked()` / `RefuseIfRegistryToolsBlocked(HWND)` in `utils.cpp` (reads
  `DisableRegistryTools` from HKCU (marked `// portable: system read`) and HKLM
  `Software\Microsoft\Windows\CurrentVersion\Policies\System`; Debug seam
  `TC_PROBE_REGTOOLS_USER_KEY` / `TC_PROBE_REGTOOLS_MACHINE_KEY`); string `IDS_REGTOOLSDISABLED` 1155
  (free slot of the bundle 1152-1167).
- Gates: `ChangePath` (box, FALSE = no accessible path), `ListCurrentPath` (silent FALSE; the core then
  calls ChangePath), `QuickRename`, `CreateDir`, `ViewFile`, `Delete`, `ContextMenu`, `EditNewFile`
  (fs3.cpp), `CopyOrMoveFromFS` (returns TRUE + cancel), `OpenFindDialog` (returns TRUE = handled, so the
  core's own Find does not open instead), `OpenActiveFolder` (nothing written to regedit's LastKey, regedit
  not started) (fs5.cpp), `EditValue` (fs.cpp; covers ExecuteOnFS and raw edit), `ExecuteMenuItem` for
  every command but `MID_FOCUS` (menu.cpp), `ExportKey` before and after its dialog - before an existing
  target file is deleted for the overwrite (export.cpp), `CFindDialog::StartSearch` and `CMD_FINDFOCUS`
  (finddlg2.cpp).

## Probe

`probe/regtools474_probe.ps1` (hidden desktop, seam keys under `HKCU\Software\TcProbe474`, registry backed
up / restored / verified identical).

- Run 1 (after, first version): 9 PASS / 7 FAIL. Six OPEN rows failed only on the probe's criterion: the
  core re-opens Change Directory after any refused typed path (its normal behaviour) - the criterion now
  ignores that dialog and counts the refusal boxes. **LIVE-CD failed for real: two boxes** - after a
  refused path change in a panel the core retries the old path on the same FS (`fileswn2.cpp`, "requested
  path is not accessible, try returning to the original path"), refused again. Fix: the FS instance
  remembers when it told the user (`RegToolsToldAt`, set after the box closes); a refusal within 2 s of it
  is silent (`SalRegToolsRetryOfTold`, saltests). The window is not extended by a silent refusal.
- Run 2 (after): **16 PASS / 0 FAIL / 1 NOT DRIVEN** (`result_after.txt`).
- Negative control, the build of main (`%TEMP%\tc474_old`): **5 PASS / 11 FAIL / 1 NOT DRIVEN**
  (`result_before.txt`) - every blocked row fails (the registry opens, Find and Export open their windows,
  a panel stored in the registry opens at start), the allowed rows pass.
- NOT DRIVEN: the real HKLM / HKCU policy keys (a standard user cannot write them) - a line of the release
  checklist.

## Checks

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`
- `python tools/check_portable_regsites.py` -> `OK (54 classified sites)`
- `build.cmd` -> `BUILD SUCCEEDED`; saltests -> `658034 checks, 0 failed`

## Translations (stop-rules §2.13, module `regedt`)

- Step 0: one new entry, `IDS_REGTOOLSDISABLED` 1155 (STRINGTABLE); no changed English text.
- `.\build.cmd`; `src\vcxproj\build_langs.cmd --export-templates --module regedt` -> the template holds
  `1155,0,"Registry editing has been disabled by your administrator (the Windows policy DisableRegistryTools)."`.
- Leftover `english_fallback` rows in `regedt.origin` before: 0 in every language.
- Dry run: 1 unique gap, ~99 chars, in each of the 8 enabled languages (cs, de, fr, nl, hu, ro, sk, es).
- Real merge `--formality prefer_more --budget 3584`: `DeepL characters sent this run: 792`, validation
  failures 0.
- Read-back of 1155 in all 8 languages: formal register (de *Ihrem*, fr *votre*, nl *uw*, ro *dvs.*,
  es *su*), "registry" as the module's other texts name it, the policy name kept verbatim, no format
  specifiers - no pin needed.
- Layout drift committed with the feature (rule of §2.13): re-laid-out controls of the Find / Options
  dialogs - cs 2, de 3, fr 3, nl 3, hu 2, ro 4, sk 2, es 3 rows; VERSION rows 185 -> 199.
- `python -m translate.slt --verify` -> `checked 306 files, 99495 entries`, `round-trip byte-exact for every file`.
- `.\build.cmd full` -> `BUILD SUCCEEDED` (22 modules x 8 languages).

## Manual

`src/plugins/regedt/help/hh/regedt/introduction_intro.htm`: one paragraph - under the Group Policy
*Prevent access to registry editing tools* the plug-in does not open the registry and its commands only say
that registry editing has been disabled.

## Review

Review 1 (independent agent, refute-first): **no MUST**. It re-ran saltests (658,034 / 0), the probe on the
branch (16 / 0 / 1 NOT DRIVEN, LIVE-CD one box) and against main (OPEN-U1, OPEN-M1, LIVE-CD fail), and a
mutation harness of the rule (machine hive ignored, only 1 blocks, REG_SZ accepted, endless retry window,
size >= 4 accepted: 3 / 3 / 1 / 2 / 1 checks fail - the tests catch wrong rules). Callers enumerated:
every registry route gated; cancel return values checked against `spl_fs.h` and `fileswna.cpp`; no import
route exists; no data loss introduced (the second Export check is before the delete of the target).

- SHOULD 1 - `architecture/13-enterprise-readiness.md` §6.1 still said "not read", roadmap row #5 open:
  **fixed** (the row says what 474 does and what is left; row #5 marked done).
- NOTE 2 - pre-existing: Export deletes an existing target before `reg.exe` / `regedit /e` runs; a failed
  export leaves no file. Data loss in a narrow case = severity 7 -> **Inbox item**
  `registry-editor-export-deletes-the-old-file-before-the-new` (source review:474), not fixed here.
- NOTE 3 - with both panels left in the registry, a start under the policy shows one box per panel: one
  action per panel, accepted (FR-003 is per action).
- NOTE 4 - a refused operation in a panel still showing a registry listing keeps the stale list until
  the next path change / refresh: allowed by the spec (US3), accepted.
- NOTE 5 - the 2-s retry window: a second deliberate path change within 2 s of closing the box on the same
  FS instance is refused silently (the instance is closed right after a refusal, so hardly reachable); on a
  very slow machine the core's retry could show a second box (cosmetic). Accepted, recorded.
- NOTE 6 - T017 and the release-checklist line are the closing step: done there.
- NOTE 7 - the merge's layout drift (e.g. cs "Zobrazit &moznosti" 70 -> 60 dialog units) is the pipeline's
  normal output (§2.13), computed by the merge's text measurement; recorded above.
