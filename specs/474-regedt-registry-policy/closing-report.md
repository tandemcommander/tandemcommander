# Closing report - 474-regedt-registry-policy
Backlog item: registry-editor-ignores-disableregistrytools - Registry Editor ignores the DisableRegistryTools policy
Outcome: closed

## What changed

- The Registry Editor plug-in reads the Windows policy `DisableRegistryTools` (Group Policy *Prevent access
  to registry editing tools*) from `HKCU` and `HKLM` `Software\Microsoft\Windows\CurrentVersion\Policies\System`
  at every entry into the registry. Any non-zero value (1 and 2 both, as Windows' Registry Editor - they differ
  only in `regedit /s`, which the plug-in does not have) refuses with one box "Registry editing has been
  disabled by your administrator (the Windows policy DisableRegistryTools)."
- Gated: the `reg:` file system (open, typed path, history, hot path, a panel stored in the registry at start,
  refresh), every FS operation (rename, new key, view, delete, context menu, new value, copy / move, Alt+F7,
  Open Folder > Active Folder, Enter / edit / raw edit of a value), the plug-in menu (Find, New Key, New Value,
  Export), Export before and after its dialog, the Find window's search start and Focus.
- Pure rule `src/common/salregtoolspolicy.h` (value forms, two hives, the retry window) with `saltests`;
  Debug-only seam `TC_PROBE_REGTOOLS_USER_KEY` / `TC_PROBE_REGTOOLS_MACHINE_KEY`.
- New string `IDS_REGTOOLSDISABLED` (regedt 1155), translated into the 8 enabled languages; one paragraph in
  the plug-in's manual (`introduction_intro.htm`); `architecture/13-enterprise-readiness.md` §6.1 and roadmap
  row #5 updated.
- With no policy value (every current user) nothing changes.

## Measurements (before / after, commands)

- Before (main 9d3629e9): `grep -rn DisableRegistryTools src` -> 0 sites; all routes traced (fix-log).
- Probe `specs/474-regedt-registry-policy/probe/regtools474_probe.ps1` on the hidden desktop
  (`tools\run_on_hidden_desktop.ps1`), seam keys under `HKCU\Software\TcProbe474`:
  - build of main (`%TEMP%\tc474_old`): **5 PASS / 11 FAIL / 1 NOT DRIVEN** - the registry opens under 1, 2,
    0xFFFFFFFF, machine 1, user 0 + machine 1, REG_BINARY 1; Find and Export open; a stored panel opens; a
    policy arriving mid-session changes nothing (`result_before.txt`);
  - feature build: **16 PASS / 0 FAIL / 1 NOT DRIVEN** (`result_after.txt`); the first run showed two boxes on
    a refused path change in a panel (the core's retry of the old path) - fixed, now one.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`
- `python tools/check_portable_regsites.py` -> `OK (54 classified sites)`
- `.\build.cmd` and `.\build.cmd full` -> `BUILD SUCCEEDED`
- saltests -> `658034 checks, 0 failed` (`TestRegToolsPolicy474`)
- translations: 1 gap x 8 languages, 792 DeepL characters, 0 validation failures, no pin;
  `translate.slt --verify` round-trip byte-exact (306 files)
- probe 16 / 0 / 1 NOT DRIVEN (main 5 / 11 / 1)

## Reviews (findings and what was done)

Review 1 (refute-first agent): no MUST; re-ran saltests, the probe on both builds and five mutants of the rule
(all caught). SHOULD 1 (the enterprise analysis still said "not read") fixed. NOTE 2 (pre-existing: Export
deletes an existing target before the export runs) -> Inbox, severity 7. NOTEs 3-5, 7 accepted and recorded
in `fix-log.md` (one box per panel at start, a stale listing until refresh, the 2-s retry window, layout drift
of the merge). NOTE 6 done at closing.

## Owed to a person (the lines added to the release checklist)

- 1 check added to `manual-checks-owed-before-the-next-release`: the Release build under the real Group Policy
  (HKCU) and once with the HKLM value - Change Drive *Registry*, a typed `reg:` path, Find and Export refused
  with one box; *Not configured* works as before.
- Add the CHANGELOG entry below to the next release's section (the tree has no `## [Unreleased]` section).

### CHANGELOG entry (for the next release's section)

```text
- **The Registry Editor plug-in ignored the administrator's "Prevent access to registry editing tools" policy** (feature 474).
  - **Before:** with Windows' `DisableRegistryTools` policy set, Windows' own Registry Editor would not open, but the plug-in still browsed, edited, searched and exported the registry.
  - **Now:** with the policy set (for the user or the machine, value 1 or 2) the plug-in refuses to open the registry in a panel, and Find, Export, New Key / Value and every edit only say that registry editing has been disabled by your administrator. Without the policy nothing changes. A policy that arrives while the program runs applies from the next step; a registry list already on screen stays until the panel is refreshed.
```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- Two boxes for one refused path change (the core retries the old path on the same file system): the file
  system now tells the user once (`SalRegToolsRetryOfTold`, saltests; probe row LIVE-CD 2 -> 1 box).

## New Inbox items (slug - title)

- `registry-editor-export-deletes-the-old-file-before-the-new` - Registry Editor export deletes the old file
  before the new export succeeds (review:474, severity 7)
