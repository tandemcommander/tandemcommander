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

## Analyze

13 of 13 requirements have a task, no CRITICAL or HIGH finding. The answers of *clarify* were written with the spec; `tasks.md` and `plan.md`
were written directly in the form of the skills' templates.

## Checks (after)

`probe/run_workflow.py` runs the `run:` steps of the workflow file itself, as the runner starts them, in fresh depth-1 clones of the branch:

| Leg | Result |
|-----|--------|
| Debug x64 + unit checks | `build.cmd` exit 0 (171 s), `saltests` exit 0 (290 s): 776578 checks, 0 failed |
| Release x64 (full) | `build.cmd full release` exit 0 (213 s): 21 plug-ins, 198 language modules, runtime closure OK |

Negative controls, each in a clone of its own:

| Change | Result |
|--------|--------|
| `SHCNF_PATH` added to `src/fileswn3.cpp` | exit 1: "Code-page call check FAILED", file and line named |
| `actions/setup-python@v7` | exit 1: "not pinned to a commit", file and line named |
| one wrong expectation in `wt465_tests.inc`, new clone | build exit 0, *Unit checks* exit 1: 1 failed, the line named |

The third control first passed (776578 checks, 0 failed) when repeated in an already built clone: MSBuild records no dependency on files
below `%TEMP%`, so the changed `.inc` was not compiled. Not a defect of the tree: there the dependency log lists all 56 `.inc` files, and the
server always starts from nothing. Repeated in a new clone it fails as shown.

This machine has vcpkg integrated into MSBuild, a GitHub runner has not: both legs repeated with `VCPkgLocalAppDataDisabled=1` - Debug and
`full release` build, exit 0, no vcpkg path in the logs. The release build does not depend on it.

- `release.py body 0.6.1`: both hashes equal the `digest` GitHub reports for the published files.
- `test_release.py` 56 OK, `test_check_workflow_pins.py` 6 OK, `test_dist_summary.py` OK.
- **`saltests` under other code pages** (manifest `activeCodePage` in a copy): 65001 0 failed; en-US (1252) **3 failed**, all of feature 465
  comparing with `GetWindowTextA`. Not a defect and not expected on GitHub: a small program shows that Windows converts window text by the
  *system* code page (1250 here) while `CP_ACP` was 1252 through the manifest; on a system whose code page is 1252 both are the same.
  Only the first real run proves it (release checklist).

## Not driven

Nothing is pushed by a run, so the workflow has not run on GitHub: the runner's image, the actions themselves, Dependabot. The publisher
rules were read from the files, not enforced.

## Review

**Review 1** - 1 MUST, 2 SHOULD, 5 NOTE:

- M1 (severity 6): with an 8.3 `TEMP`, as GitHub's runners have (`C:\Users\RUNNER~1\...`), `saltests` had 7 failed checks (`saltests.cpp`
  6503, 6798, 6832, 10091, 10097, `cp520_tests.inc` 217 twice); the probe had hidden it by a long `TEMP`. Fixed: `saltests` uses the long form
  of the temporary folder (`UseLongTempPath535`), and the probe now runs with an 8.3 `TEMP`. Only the tests compare paths this way.
- S1, S2: `check_workflow_pins.py` let through `? uses`, alias and escaped keys, a local action outside `.github/actions` and
  `persist-credentials` outside `with:`. All refused now, with tests.
- N1: `english.slg` does carry the product name (22 of 22), the eight translated languages do not. §9.1 corrected.
- N2: the TBS hash of the leaf certificate, read with `New-CIPolicyRule -Level LeafCertificate`, replaces the SHA-1 thumbprint in §9.1;
  AppLocker has no rule by certificate.
- N3: the date of the pinned commit corrected. N4 (the runner's newer compiler) and N5 (measured above) belong to the first real run.

Found while repeating the checks (both would have made runs on the server fail now and then; severity 3, fixed):

- The "this is linear" checks of `git458_tests.inc` and of the numbered names allowed 10 s on the wall clock. One input needs 8 s here;
  with parallel builds both runs of the working tree took 10.0 - 10.2 s and failed. They now measure the thread's processor
  time against 60 s.
- `TestFileIO` failed when the length of `TEMP` made its deep folder exactly 300 characters long (`< 300`, then `> 300` expected).

After these fixes, both at the same time: 8.3 `TEMP` 776600 checks, 0 failed; long `TEMP` 776608 checks, 0 failed (the difference: 8.3
variants of the paths some tests make).

**Review 2** (of the commit before the previous paragraph) - 1 MUST, 1 SHOULD, 4 NOTE; the fixes of review 1 confirmed:

- M1: the 10 s wall-clock bounds; found and fixed by the run at the same time (above).
- S1: `dist` started from PowerShell 7 passed its certificate check, then failed at signing: `sign_release.ps1` inherited the module path
  too. `build.cmd` and `setup/build_setup.cmd` now clear `PSModulePath` for themselves and all they start.
- N1: `RELEASE.md` and `release.py` still called the tracked notes the published text. Corrected.
- N2: `{? uses` and `persist-credentials` as the text of another value passed the pin check. Refused, with tests.
- N3 (container images: none used, not asked) and N4 (what only the first real run shows) stay; N4 is a line of the release checklist.

**Review 3** (of 709ac45f8) - 0 MUST, 0 SHOULD, 6 NOTE, the highest of severity 2; nothing changed since review 1 could be refuted:

- N1 one place of the release skill still calls the tracked notes the published text; N2 the bound of the numbered-names check is only about
  1.5 times below a slow version (88 s); N3 a comment names the old bound; N4 contrived YAML passes the pin check; N6 "eight records" in
  `RELEASE.md`. By the maintainer's rule for a round of severity 1 - 3 only, not fixed here: item `small-leftovers-of-review-535`.
- N5: refused although harmless (for example a script line beginning with `? `); none in the tree, on the safe side, left.

**Final runs of the workflow's steps at 709ac45f8** (new clones, 8.3 `TEMP`, no vcpkg, both at the same time): Debug - `build.cmd` exit 0,
`saltests` 776578 checks, 0 failed; Release - `build.cmd full release` exit 0, 21 plug-ins, 198 language modules, runtime closure OK.
