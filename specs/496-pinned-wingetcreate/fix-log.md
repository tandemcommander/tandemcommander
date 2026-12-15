# Fix log - 496 pinned wingetcreate

Backlog item `winget-publishing-runs-an-unverified-wingetcreate-with-token` (severity 5, area
build-release, source analysis:2026_12_13 - Codex SEC-06, Antigravity TC-SEC-025 / TC-SEC-060 part 3).
No maintainer decisions on the item.

## Measurement before (main at 96e86b5b)

- `tools/winget/publish.ps1` (Submit part): `Get-Command wingetcreate` → else `%TEMP%\wingetcreate.exe`
  (reused if present) → else `Invoke-WebRequest https://aka.ms/wingetcreate/latest`; no version, hash or
  signer check; the token is read before. `-SkipSignatureCheck` only warns, also with `-Submit`.
  Reachable: `publish.ps1 -Submit` (maintainer, README) and `.github/workflows/winget-publish.yml` on
  every published non-pre-release.
- `aka.ms/wingetcreate/latest` → 301 →
  `https://github.com/microsoft/winget-create/releases/download/v1.28.1.0/wingetcreate.exe`.
  Downloaded: 39,764,496 bytes, SHA-256 `63D980BA79E97042395BD6EB5992C2DB9E01E9E7A8A22958A95C288F27310413`;
  GitHub's release API reports the same digest for the asset. Authenticode Valid, signer
  `CN=Microsoft Corporation, O=Microsoft Corporation, L=Redmond, S=Washington, C=US`, issuer
  `CN=Microsoft Code Signing PCA 2024, O=Microsoft Corporation, C=US`, file version 1.28.1.0.
- On this machine `Get-Command wingetcreate` = `C:\Users\...\WindowsApps\wingetcreate.exe`,
  attributes `Archive, ReparsePoint`, length 0 (the Store app alias; cannot be hashed).
- Probe `probe/winget_publish_probe.ps1` (script probe - no GUI, no registry, the product is not
  started, so no hidden desktop is needed): a fake `wingetcreate.exe` first on PATH records its
  environment; `publish.ps1` runs in a child Windows PowerShell 5.1 with TEMP in the probe's folder,
  `-Version 9.9.9 -LocalFile setup\output\tandemcommander-0.6.0-x64-setup.exe` (validly signed with
  the codesign.cfg thumbprint). First run (4 rows) at 96e86b5b: R1 `-SkipSignatureCheck -Submit` exit 0
  "Pull request opened", fake received `WINGET_CREATE_GITHUB_TOKEN` and `WINGET_PAT`; R2 `-Submit` -
  the same; R3 no token - stops on "no GitHub token", nothing verified; R4 helper missing. 4/4 FAIL.

## Design (spec Clarifications)

- New `tools/winget/wingetcreate-pin.ps1` (dot-sourced; named `-pin` so it can never be taken for
  `wingetcreate` itself): the pin (v1.28.1.0, versioned URL, SHA-256, signer subject, issuer prefix),
  `Test-WingetCreateFile`, `Get-VerifiedWingetCreate`, `Invoke-WithoutToken`.
- A `wingetcreate` on PATH is never run; a plain `.exe` there is copied into the private folder and the
  copy checked (passing → used, else discarded and the pinned URL downloaded). The checked copy is the
  file that runs - no check-then-run window on a PATH folder.
- Private folder `%TEMP%\tc-wingetcreate-<guid>`, new each run, removed in `finally` (also on `Fail`,
  whose `exit` runs the `finally` blocks - probe rows count leftovers: 0).
- Token looked up only after the checks; `winget validate` runs without `WINGET_PAT` /
  `WINGET_CREATE_GITHUB_TOKEN` in the environment.
- `-Submit -SkipSignatureCheck` refused at the start.
- Test seam `-WingetCreateUrl` (default the pin); the hash and signer are not parameters.
- The pin variable is `$WingetCreatePinnedUrl`, not `$WingetCreateUrl`: the dot-source would otherwise
  overwrite the parameter of the same name.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

1. **`winget validate` inherited the token** (severity 3): in CI the step's environment carries
   `WINGET_PAT`, and `winget` is looked up on PATH. Before: probe R7 against main - the fake `winget`
   saw `pat=probe-not-a-real-token`. After: `Invoke-WithoutToken` - R7 PASS, `pat=` empty.
2. **The workflow's first step received the secret only to test its presence** (severity 2): now
   `HAS_WINGET_PAT: ${{ secrets.WINGET_PAT != '' }}`. Checked: the YAML parses
   (`yaml.safe_load`, env keys INPUT_VERSION, INPUT_SUBMIT, EVENT_NAME, TAG_NAME, HAS_WINGET_PAT). Not run
   on GitHub here (nothing leaves the machine) - owed: the next release's workflow run shows
   "Submit: True" when the secret exists (release checklist line).
3. **The workflow started `powershell.exe` by a PATH lookup in the step that carries the token**
   (severity 2): now `Join-Path $env:SystemRoot 'System32\WindowsPowerShell\v1.0\powershell.exe'`.

## Measurement after

`probe/result_after.txt` (branch 496, `-Network`): 7/7 PASS at round 1; 9/9 after round 2 (see Review).

| Row | What | Before (main, `result_before.txt`) | After |
|---|---|---|---|
| R1 | `-SkipSignatureCheck -Submit` refused, fake not run, no manifests | FAIL (exit 0, fake got token) | PASS (exit 1) |
| R2 | fake on PATH + tampered download | FAIL (exit 0, fake got token) | PASS (exit 1, "SHA-256 mismatch", fake not run, 0 folders left) |
| R3 | genuine copy via file:// + no token | FAIL (nothing verified) | PASS (verified line before "no GitHub token") |
| R5 | genuine file first on PATH, URL to nowhere | NOT DRIVEN (no seam) | PASS ("from PATH", no download) |
| R6 | real pinned URL over the network, the user's PATH (WindowsApps alias) | NOT DRIVEN (no seam) | PASS (alias ignored: "an app alias or link"; GitHub download verified) |
| R7 | fake `winget` on PATH, `-SkipSignatureCheck` without `-Submit` | FAIL (winget saw WINGET_PAT) | PASS (exit 0, token absent) |
| R4 | `Test-WingetCreateFile`: genuine / tampered / unsigned with own hash / notepad.exe (signer `Microsoft Windows`) with own hash | FAIL (no helper) | PASS (accepted / refused / refused NotSigned / refused unexpected signer) |

Negative control = the "before" column: the same probe against `main`'s publish.ps1 in a temporary
worktree (`git worktree add --detach <tmp>\neg-main main`, removed afterwards) - 5 FAIL, 2 NOT DRIVEN.
R5 is its own control for the PATH route: its URL points at nothing, so it passes only if the PATH copy
was used.

Not covered by a row: a file with the pinned hash but a non-PCA issuer (no such file exists to test
with; the issuer check is one `StartsWith` line, read in review).

## Checks

- `python tools/check_encoding.py --strict` → `TOTAL: 0 finding(s)`.
- No C++ / resource / string change: `build.cmd`, `saltests` and the `.slt` refresh do not apply (the
  change is release tooling only).
- `git status` after every probe run: only the feature's files (the probe removes `manifests\9.9.9`).

## Analyze (speckit-analyze)

0 CRITICAL, 0 HIGH. LOW C1 (no separate row for a failed download / `-Token` on the command line -
same code path as R2) and LOW F1 (spec says "a Microsoft code-signing CA", data model the exact prefix)
accepted.

## Owed to a person (release checklist lines)

- The item's person part: replace `WINGET_PAT` with a token limited to the winget-pkgs fork
  (fine-grained, or a bot account owning the fork); give the workflow a protected `release` environment
  holding the secret.
- After the next published release: the *Publish to winget* run log shows `wingetcreate 1.28.1.0
  verified` and the pull request opens (first run of the changed workflow on GitHub).

## Review

### Round 1 (independent agent, refute-first)

No MUST. Reproduced: probe on the branch 7/7 PASS (own worktree, `-Network`), against `main` 5 FAIL /
2 NOT DRIVEN; drove the submit path the probe never reaches (pin replaced by the hash of `vswhere.exe`
in a copy, `-Submit` with a dummy token: the checked copy ran from `%TEMP%\tc-wingetcreate-<guid>`, a
non-zero exit led to "wingetcreate submit failed", exit 1, no folder left). Callers enumerated
(workflow, README, `backlog/RELEASE.md`, `/tandem-release` reference): none combines
`-SkipSignatureCheck -Submit`; feature 447's use of `-SkipSignatureCheck` without `-Submit` still works.

- **S1** (SHOULD) the token-carrying workflow step itself runs under `shell: pwsh`, which the runner
  finds on PATH (`GITHUB_PATH` first); the new comment claimed more than the full-path
  `powershell.exe` gives. Done: the comment now states the limit (the step's own shell is found on PATH;
  only `actions/checkout` runs before it). Changing the step's `shell:` to an absolute path cannot be
  tested without a run on GitHub (the runner picks the script's extension from the shell name) - a
  broken release workflow would be worse than the residual risk, so it went to the Inbox:
  `winget-workflow-token-step-runs-pwsh-found-on-path` (severity 3, `review:496`).
- **N1** (NOTE) R4 did not prove the subject check on its own (notepad.exe fails both subject and
  issuer). Done: R4 case `dotnet.exe` (signer `CN=.NET`, issuer `Microsoft Code Signing PCA 2011` -
  passes the issuer check, fails only the subject): refused "unexpected signer: CN=.NET, ...". R4 5 cases
  PASS. The issuer check alone still has no file to test with (noted above).
- **N2** (NOTE) README bump step 4 used `-Version <version>` for the wingetcreate version and would
  rewrite a released version's committed manifests. Done: step 4 points at the probe's R6, the manual
  form uses `-Version 9.9.9 -LocalFile <signed installer>` with no token and says to delete
  `manifests\9.9.9`.
- **N3** (NOTE) a failing `Copy-Item` of the PATH file ended the script instead of falling back to the
  download. Done: the copy is inside the try; a failure is named ("cannot be copied: ...") and the pinned
  release is downloaded. Not driven by a row (a locked file on PATH); read.
- **N4** (NOTE) same-user code could race the private folder or read the parent's environment - outside
  the item; no change.

After the fixes: probe `result_after.txt` 7/7 PASS (R4 5 cases); encoding guard TOTAL: 0.

### Round 2 (independent agent, refute-first)

Reproduced the branch (a2dc56c0) 7/7 PASS and `main` 5 FAIL / 2 NOT DRIVEN; checked the round-1 fixes
(all right).

- **M1** (MUST) the pinned `wingetcreate.exe` is framework-dependent and needs .NET 9; this machine has
  6.0.11 / 7.0.8 / 8.0.5, so a local `-Submit` (the fallback `backlog/RELEASE.md` names) would print
  "verified" and then fail to start; the README said nothing has to be installed; no row ever started
  the genuine file. Measured by me: `wingetcreate.exe --help` → exit `0x80008096` "You must install or
  update .NET ... Framework: 'Microsoft.NETCore.App', version '9.0.0' (x64)". With a private .NET
  9.0.23 runtime (zip from `builds.dotnet.microsoft.com`, SHA-512 equal to the release metadata,
  extracted under the run's temp folder, nothing installed) and `DOTNET_ROOT` pointing at it:
  `--help` prints "Windows Package Manager Manifest Creator v1.28.1.0" and the command list, exit 1,
  318 ms. Done: `$WingetCreateDotNetMajor = '9'` in the pin; after the checks publish.ps1 starts the
  copy once with `--help` (no token, clean environment) and stops on a .NET host error
  (`0x800080xx`) with "cannot start (...) - it needs the .NET 9 runtime (x64), e.g. winget install
  Microsoft.DotNet.Runtime.9", before the token is looked up; README (prerequisite, steps, bump step 3,
  Troubleshooting) and the script's help say so; the runner image's .NET 9 is an assumption checked
  by the release-checklist line (first release run). Keeping the pin is the item's *Expected*; the
  Store alias stays unused (it cannot be checked).
- **S1** (SHOULD) the hash pins only the launcher; `DOTNET_ROOT` (and `DOTNET_STARTUP_HOOKS`,
  `DOTNET_ADDITIONAL_DEPS`, `CORECLR_*`, `COR_*`, ...) choose the runtime code that gets the token -
  reproduced by the reviewer with a planted `hostfxr.dll` (it recorded the token; "Pull request opened",
  nothing submitted). Done: `Invoke-WingetCreate` runs every wingetcreate start with the token
  variables and every `DOTNET_*` / `CORECLR_*` / `COR_*` / `COMPlus_*` variable removed (restored
  afterwards) and sets `WINGET_CREATE_GITHUB_TOKEN` for the submitting run only.
- **N1** (NOTE) the error said "the downloaded wingetcreate" also for a PATH copy. Done: "the
  wingetcreate copy from <source>".
- **N2** (NOTE) no row started the genuine copy. Done: R3/R5/R6 now pass the start check's outcome
  (on this machine they stop on "cannot start (0x80008096" with the runtime named, after "verified",
  before any token; with a system .NET 9 they expect "no GitHub token"), R9 starts the genuine copy.

New probe rows: **R8** `Invoke-WingetCreate` with `DOTNET_ROOT`, `DOTNET_STARTUP_HOOKS`,
`DOTNET_ADDITIONAL_DEPS`, `CORECLR_ENABLE_PROFILING`, `CORECLR_PROFILER_PATH`, `COR_PROFILER`,
`COMPlus_EnableDiagnostics` and `WINGET_PAT` set in the parent: the child (an env-dumping exe) sees only
`WINGET_CREATE_GITHUB_TOKEN`; the parent's values are back afterwards and the token variable gone.
**R9** (`-DotNet9Root`, only without a system .NET 9) the genuine copy with `DOTNET_ROOT` at the
private .NET 9: started directly it runs (control: banner, exit 1); through `Invoke-WingetCreate` the
host finds no .NET 9 (exit `0x80008096`) - the variable is not inherited. A planted `hostfxr.dll` row
was not added (it needs a native build in the probe); R9 shows the same variable has no effect.

After: `probe/result_after.txt` 9/9 PASS (`-Network -DotNet9Root`); encoding guard TOTAL: 0.
Owed to a person (release checklist line updated): the first release run shows no "cannot start"; on
the fallback machine install the .NET 9 runtime once and see `verified` then `no GitHub token`.

### Round 3 (independent agent, refute-first)

No MUST, no SHOULD. Reproduced 9/9 PASS at e444409e and 7 FAIL / 2 NOT DRIVEN against `main`; drove
the submit path end to end in its own copy (pin replaced by a stand-in that records its environment,
signer check skipped there): the `--help` start check ran without token and loader variables, the
`submit` run saw only `WINGET_CREATE_GITHUB_TOKEN`, a failing submit exited 1, the folder was removed.
Negative control of the removal: with the pattern set to match nothing, the genuine copy started on the
private .NET 9 via `DOTNET_ROOT`; with the shipped pattern 0x80008096. `_DOTNET_TEST_*` variables and a
changed `ProgramFiles` did not move the runtime on this machine (registered install location wins).

- **N1** `ProgramFiles` was passed on; when no .NET install location is registered, the host's default
  folder comes from it. Done: `Invoke-WingetCreate` sets `ProgramFiles` to
  `[Environment]::GetFolderPath('ProgramFiles')` for the child and restores it; R8 plants
  `ProgramFiles` in the parent and checks the child sees the real folder (the env dump compares names
  case-insensitively: this session's environment spells it `PROGRAMFILES` - the first R8 run after the
  change failed on that, a probe defect, fixed). README sentence narrowed ("registered or default
  installed location").
- **N2** `quickstart.md` outdated (7 rows, no `-DotNet9Root`). Done: 9 rows, `-DotNet9Root`, the
  two possible stops of R3/R5/R6, negative control 7 FAIL / 2 NOT DRIVEN.
- **N3** .NET 9 support ended 2026-11-10; runner images drop unsupported runtimes. Done: README says
  so and what to do when the workflow stops on *cannot start* (move the pin, or install .NET 9 in a step).
- **N4** `tools/release/release.py` comment cited `publish.ps1:119-207`; the code moved by 22 lines.
  Done: `:141-229` (checked: line 141 is `$headingPattern`, as 119 was on `main`).

After: `probe/result_after.txt` 9/9 PASS; encoding guard TOTAL: 0.
