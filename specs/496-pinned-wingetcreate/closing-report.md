# Closing report - 496-pinned-wingetcreate
Backlog item: winget-publishing-runs-an-unverified-wingetcreate-with-token - winget publishing runs an unverified wingetcreate with the publishing token
Outcome: closed

## What changed

- `tools/winget/wingetcreate-pin.ps1` (new, dot-sourced): the pin of wingetcreate 1.28.1.0 (versioned
  GitHub release URL, SHA-256 `63D980BA...0413`, signer subject, issuer prefix, .NET major 9);
  `Test-WingetCreateFile`, `Get-VerifiedWingetCreate` (new private folder, PATH file only as the source
  of a checked copy, else the pinned download; checked in place; folder removed on failure),
  `Invoke-WingetCreate` (clean environment: no token variables, no `DOTNET_*` / `CORECLR_*` / `COR_*` /
  `COMPlus_*`, real `ProgramFiles`; the token only for the submitting run), `Invoke-WithoutToken`,
  `Test-DotNetHostFailure`.
- `tools/winget/publish.ps1`: `-Submit -SkipSignatureCheck` refused at the start; `winget validate`
  without the token; on `-Submit` the verified copy is obtained, reported, started once with `--help`
  (a .NET host error stops with the runtime named) and only then is the token looked up; the folder is
  removed in `finally`; test parameter `-WingetCreateUrl` (the hash pin still applies); help text.
  `%TEMP%\wingetcreate.exe` and `aka.ms/wingetcreate/latest` are no longer used.
- `.github/workflows/winget-publish.yml`: the first step tests `secrets.WINGET_PAT != ''` instead of
  receiving the token; the token step starts `powershell.exe` by its full path; the comment states the
  remaining limit (the step's own `pwsh`).
- `tools/winget/README.md`: the .NET 9 prerequisite, *The pinned wingetcreate*, *Updating the pinned
  wingetcreate*, new Troubleshooting entries.
- `tools/release/release.py`: a comment's line reference into `publish.ps1` updated.

No `CHANGELOG.md` entry: release tooling with no user-visible effect (constitution, *Release
documentation*). No product code, UI string or translation changed; nothing under
`tools/winget/templates/`; `PRIVACY.md` unaffected (the release tooling is not product communication).

## Measurements (before / after, commands)

Probe `specs/496-pinned-wingetcreate/probe/winget_publish_probe.ps1` (command in `quickstart.md`):

- before (main 96e86b5b, the same probe in a temporary worktree): 7 FAIL / 2 NOT DRIVEN - a fake
  `wingetcreate.exe` first on PATH ran and received `WINGET_CREATE_GITHUB_TOKEN` and `WINGET_PAT` (R1
  with `-SkipSignatureCheck -Submit`, R2 with a validly signed installer), a fake `winget` received
  `WINGET_PAT` (R7); `result_before.txt` holds the first 7-row form of that run.
- after: 9/9 PASS (`result_after.txt`): R1 refused; R2 fake never run, tampered download refused on
  SHA-256; R3/R5/R6 the genuine copy (file://, from PATH, from GitHub over the network with the
  WindowsApps alias ignored) verified, then stopped by the start check (no .NET 9 here) before the
  token; R7 winget without token; R8 clean environment of wingetcreate; R9 `DOTNET_ROOT` to a private
  .NET 9 is not inherited (control: started directly it runs); R4 the file check (genuine / tampered /
  unsigned / `CN=.NET` / `CN=Microsoft Windows`).
- measured by hand: `aka.ms/wingetcreate/latest` → v1.28.1.0; the asset's SHA-256 equals GitHub's
  digest; `wingetcreate.exe --help` here → `0x80008096` (needs .NET 9.0); with a private .NET 9.0.23
  runtime → banner, exit 1, 318 ms.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` → `TOTAL: 0 finding(s)`.
- `.\build.cmd` → `BUILD SUCCEEDED` (nothing compiled changed; saltests not applicable - no core or
  `src/common` change; no `.slt` refresh - no UI string).
- Probe 9/9 PASS; workflow YAML parses (`yaml.safe_load`).

## Reviews (findings and what was done)

- Round 1: no MUST. S1 (the token step's own `pwsh` is found on PATH) → comment corrected, Inbox item;
  N1 subject check proven alone (`dotnet.exe` row), N2 README bump step, N3 PATH copy failure falls back
  - fixed.
- Round 2: M1 the pinned release needs the .NET 9 runtime (a local submit would fail after "verified")
  → start check before the token, documented, person line; S1 `DOTNET_ROOT` & co. choose the runtime
  that gets the token (reproduced with a planted hostfxr) → clean environment; N1/N2 fixed, rows R8/R9.
- Round 3: no MUST, no SHOULD. N1 `ProgramFiles` → set to the real folder, R8 covers it; N2 quickstart,
  N3 .NET 9 end of support in README, N4 `release.py` line reference - fixed.

## Owed to a person (the lines added to the release checklist)

Two lines of `manual-checks-owed-before-the-next-release`:
- the item's person part: a token limited to the winget-pkgs fork (fine-grained or a bot account) and a
  protected `release` environment holding it (`environment: release` on the job);
- the first *Publish to winget* run after 496 shows the pinned download, `verified`, no `cannot start`
  (the runner image's .NET 9), and opens the pull request; on the fallback machine install the .NET 9
  runtime once and see `verified` then `no GitHub token` with no token set.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- `winget validate` inherited the token (severity 3) - R7.
- The workflow's first step received the secret only to test its presence (severity 2).
- The token step started `powershell.exe` by a PATH lookup (severity 2).

## New Inbox items (slug - title)

- winget-workflow-token-step-runs-pwsh-found-on-path - The winget workflow's token step runs a pwsh the
  runner finds on PATH (severity 3, review:496).
