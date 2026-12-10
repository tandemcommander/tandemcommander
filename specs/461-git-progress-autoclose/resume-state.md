# Resume state of 461 (saved 2026-12-10, before a restart of the machine)

Nothing committed yet; every change is in the working tree of branch `461-git-progress-autoclose`.
No Tandem Commander instance of the probe runs; the registry key was restored from the probe's
backup (`reg_backup_b0a2c8...reg`, SHA-256 A279FEF1..., identical after the import).

## Done

- Code (T003-T024), review fixes 1-4 and 7 (fix-log *Review 1*), build Debug x64 0 errors,
  saltests 657,597 / 0 failed, check_encoding TOTAL 0, clang-format (churn outside the change
  reverted).
- Help (`plugins_gitclient.htm`, `configuration_gitclient.htm`), CHANGELOG `[Unreleased]`, the
  manual-checks backlog item, contract C3 texts, data-model.
- Translations: templates exported, `translate.merge` (3,552 DeepL characters), pins in
  `translations/ui-overrides.json` (`_feature_461`, removed pins of the retired ids), re-merged,
  `translate.slt --verify` byte-exact.
- Probe `probe/probe461.ps1` (+ `slow_transport.py`): rows R1-R12 run on the build *before* the
  review fixes - all PASS after the probe fixes (`result_2026-12-10_all1.txt` + `_rest1.txt`);
  R13 / R14 added for the review fixes. Run `_all2` failed at once (the system ran out of commit
  memory: git.exe could not start - not the product); run `_all3` was stopped for the restart
  (partial file).

## To do (in this order)

1. Run the whole probe on the current build (hidden desktop):
   `powershell -File tools\run_on_hidden_desktop.ps1 -Log <scratch>\p461.txt -WaitSeconds 3500
   -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File
   specs\461-git-progress-autoclose\probe\probe461.ps1 -Exe
   build\tandemcommander\Debug_x64\tandemcommander.exe -Tag _final"` - expect 0 FAIL (R13, R14
   new); check its REGISTRY line. Before: no tandemcommander.exe may run (the probe refuses).
2. Regression probes 451 / 452 / 459 / 460 (rows that still apply; 451's Run in Background /
   success band rows are gone by design).
3. `build.cmd full` (language modules with the new strings) - must succeed.
4. Fill in the fix-log (probe table, regression), FEATURE-HISTORY entry `- 461-` and the area
   index line (Git Client: add 461), `closing-report.md`, mark T026-T032 in tasks.md.
5. Commit on the branch (no push), then report to the maintainer in Czech. Mention: a panel path
   and the C: drive's last path in the maintainer's settings point into the probe's scratch
   fixture (an instance of the maintainer ran while a probe session had changed the key,
   15:54-16:00) - harmless, the program falls back when the folder is gone.
