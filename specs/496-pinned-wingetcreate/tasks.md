# Tasks: winget publishing runs only a pinned, verified wingetcreate

**Input**: `specs/496-pinned-wingetcreate/` (spec.md, plan.md, research.md, data-model.md, contracts/publish-ps1.md, quickstart.md)
**Tests**: the feature's script probe (the measurement of the item) - requested by the run's procedure (measure before / after).

## Phase 1: Setup

- [X] T001 Create `specs/496-pinned-wingetcreate/fix-log.md` with the step-3 measurement (aka.ms redirect, hash, signer, alias reparse point, probe before 4/4 FAIL)
- [X] T002 Copy the measurement probe into `specs/496-pinned-wingetcreate/probe/winget_publish_probe.ps1` and its before output into `specs/496-pinned-wingetcreate/probe/result_before.txt`

## Phase 2: Foundational

- [X] T003 Create `tools/winget/wingetcreate-pin.ps1` (ASCII, PS 5.1): the pin (version, URL built from it, SHA-256, signer subject, issuer prefix) and `Test-WingetCreateFile -Path -Sha256` returning `$null` or the reason (SHA-256 mismatch / signature status / unexpected signer / unexpected issuer)

## Phase 3: User Story 1 - the token reaches only the pinned wingetcreate (P1)

**Independent test**: probe rows R2, R3, R4, R5, R6, R7.

- [X] T004 [US1] Add `Get-VerifiedWingetCreate -Url` to `tools/winget/wingetcreate-pin.ps1`: new private folder `tc-wingetcreate-<guid>` under the temp path (refuse if it exists), a regular-file `wingetcreate.exe` on PATH copied in and checked (passing → used; failing / reparse point → named, discarded), else download `-Url` into it; check; return `@{ Path; Folder; Source }` or throw after removing the folder
- [X] T005 [US1] In `tools/winget/publish.ps1`: dot-source the helper, add `-WingetCreateUrl` (default the pin), replace the PATH / `%TEMP%` / aka.ms block with `Get-VerifiedWingetCreate` placed **before** the token lookup, print the verified line, run the verified copy, remove the folder in `finally`; remove `$WingetCreateUrl = aka.ms` constant
- [X] T006 [US1] In `tools/winget/publish.ps1`: run `winget validate` without `WINGET_PAT` / `WINGET_CREATE_GITHUB_TOKEN` in the environment (restore after)
- [X] T007 [US1] Update the help text of `tools/winget/publish.ps1` (DESCRIPTION, `-Token`, new `-WingetCreateUrl`)

## Phase 4: User Story 2 - an unverified installer is never submitted (P1)

**Independent test**: probe row R1.

- [X] T008 [US2] In `tools/winget/publish.ps1`: refuse `-Submit` with `-SkipSignatureCheck` right after the parameters, exit 1; update the `-SkipSignatureCheck` help

## Phase 5: User Story 3 - bump procedure (P2)

- [X] T009 [US3] `tools/winget/README.md`: replace "downloaded on demand when it is not on PATH" with the pin; add a section *Updating the pinned wingetcreate* (read the new release, download, `Get-FileHash`, `Get-AuthenticodeSignature`, compare with GitHub's asset digest, change version + SHA-256 in `wingetcreate-pin.ps1`, run publish without `-Submit` and the probe); add the new errors to Troubleshooting

## Phase 6: Polish & cross-cutting

- [X] T010 [P] `.github/workflows/winget-publish.yml`: *Resolve* step tests `HAS_WINGET_PAT: ${{ secrets.WINGET_PAT != '' }}` instead of receiving the secret; *Generate* step starts `powershell.exe` by its full path; header comments updated
- [X] T011 Run the probe after the change → `specs/496-pinned-wingetcreate/probe/result_after.txt`, 7/7 PASS (rows R5-R7 added); negative control (the probe against `main`'s publish.ps1 = the before run)
- [X] T012 `python tools/check_encoding.py --strict` → `TOTAL: 0 finding(s)`; YAML of the workflow parses; `git status` clean after the probe
- [X] T013 Release-checklist lines for the person part (fork-limited token, protected `release` environment) at closing; record in `fix-log.md`

## Dependencies

T001-T002 → T003 → T004 → T005-T008 (same file, sequential) → T009, T010 (parallel) → T011 → T012 → T013.

## Parallel opportunities

T009 and T010 touch different files.

## Implementation strategy

MVP = US1 + US2 (both P1, one script); US3 documentation; then polish.
