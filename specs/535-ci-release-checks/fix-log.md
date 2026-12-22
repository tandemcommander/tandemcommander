# Fix log - 535-ci-release-checks

## Measured before (HEAD 7b645bec7, fresh clones)

- `gh run list --workflow pr-msbuild.yml`: 0 runs. No `push` trigger.
- The workflow's own command (`msbuild salamand.sln /t:Rebuild ... /warnaserror`), Debug: **x64 exit 1** (37 LNK4217, 28 C4267, 8 LNK4198,
  2 LNK4075, 2 C4018, 1 C4005) and **Win32 exit 1** (also C4995 in `fileswn3.cpp`, LNK2019). Every pull request would have been red.
- `build.cmd full` exit 0, `build.cmd full release` exit 0, `saltests` 776582 checks, 0 failed, in fresh clones.
- 10 `uses:` lines, none pinned. `winget-publish.yml` and `pr-msbuild.yml` kept the token in the clone.
- Certificate of the published 0.6.1 installer: valid 2026-08-03 to **2027-08-03 16:29:20**; `salupdinstall.h` said 2027-03-08.
- `True` (from `ae17da1a4`) and `probe.obj` (from `d855eec6f`): no build file, script or source names them (`git grep`).
- AppLocker / WDAC values: `Get-AppLockerFileInformation` and `New-CIPolicyRule -Level Publisher` on the published 0.6.1 files.

## Findings fixed on the way (severity 5 or less)

- **`release.py artifacts` and `build.cmd dist` failed when started from PowerShell 7** (severity 3): powershell.exe 5.1 inherited
  PowerShell 7's `PSModulePath`, could not load `Get-AuthenticodeSignature` / `Cert:`, so 229 of 229 validly signed files were reported
  unsigned and the certificate as missing. Both now start 5.1 without the variable. Before: "229 of 229 ... not validly signed",
  `certificate_present False`; after: OK, `True`. Test `test_signature_is_read_when_started_from_powershell_7` fails with the old code.
- `.claude/skills/tandem-release/reference.md` still told to switch the winget workflow off (settled 2026-10-08).
- `README.md` listed 7 of the 12 guards of `build.cmd`.
