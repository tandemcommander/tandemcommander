# Implementation Plan: winget publishing runs only a pinned, verified wingetcreate

**Branch**: `496-pinned-wingetcreate` | **Date**: 2026-12-15 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/496-pinned-wingetcreate/spec.md`

## Summary

`tools/winget/publish.ps1 -Submit` stops handing the publishing token to whatever `wingetcreate` it
finds. A new helper `tools/winget/wingetcreate-pin.ps1` (dot-sourced; functions and the pin only) holds the
pin of wingetcreate v1.28.1.0 (versioned release URL, SHA-256, signer) and two functions:
`Test-WingetCreateFile` (SHA-256 + Authenticode Valid + exact Microsoft Corporation subject + Microsoft
Code Signing PCA issuer; returns `$null` or the reason) and `Get-VerifiedWingetCreate` (creates a fresh
private folder under `%TEMP%`, fills it from a regular-file `wingetcreate.exe` on PATH when that copy
passes, else from the pinned URL, checks the copy, returns its path and folder or throws). publish.ps1:
refuses `-Submit -SkipSignatureCheck` at the start; runs `winget validate` without the token in its
environment; on `-Submit` obtains the verified copy **before** it looks up `-Token` / `WINGET_PAT`, prints
the verified line, runs the copy, removes the folder in `finally`; gains a test parameter
`-WingetCreateUrl` (default the pin; the hash still applies). The workflow tests the secret's presence
by an expression instead of passing it into its first step and starts `powershell.exe` by its full
path. README: the pin, the bump procedure, the new errors. Probe `winget_publish_probe.ps1` (4 rows,
before 4/4 FAIL).

The item has no maintainer decisions (`## Decisions` absent); nothing is followed or excepted.

## Technical Context

**Language/Version**: Windows PowerShell 5.1 (the script's documented target; also runs under pwsh), YAML (GitHub Actions)
**Primary Dependencies**: in-box cmdlets `Get-FileHash`, `Get-AuthenticodeSignature`, `Invoke-WebRequest`; wingetcreate v1.28.1.0 (external, pinned)
**Storage**: a private temporary folder per run, removed at the end; manifests under `tools/winget/manifests/<version>/` (unchanged behaviour)
**Testing**: script probe `specs/496-pinned-wingetcreate/probe/winget_publish_probe.ps1` (no GUI, no registry, no product run - the hidden desktop is not needed); `tools/check_encoding.py --strict`
**Target Platform**: Windows 11 maintainer machine; GitHub `windows-latest` runner
**Project Type**: release tooling (script + CI workflow)
**Performance Goals**: n/a (one ~40 MB download per submission)
**Constraints**: ASCII only, PS 5.1 compatible (the script's header says so); nothing under `tools/winget/templates/` changes; no product code changes; nothing is submitted while testing (rows that reach the genuine wingetcreate run without a token)
**Scale/Scope**: 2 scripts, 1 workflow, 1 README

## Constitution Check

| Principle | Check | Result |
|---|---|---|
| I Build reproducibility | the build is untouched; the release tooling becomes more deterministic (pinned tool instead of a floating "latest") | PASS |
| II Backward compatibility | product untouched. Tooling: `-Submit -SkipSignatureCheck` now refused - a deliberate tightening named by the item; every other switch keeps its meaning; a new optional parameter | PASS |
| III Incremental modernization | small, contained change | PASS |
| IV Windows commitment | Windows-only cmdlets | PASS |
| V Plugin architecture | untouched | PASS |
| VI UI consistency | no UI | PASS |
| Release documentation | internal tooling, no user-visible effect: no `CHANGELOG.md` entry (the constitution records tooling only when users or plug-in authors rely on it) | PASS |
| Public claims | `PRIVACY.md` covers the product; the release tooling's downloads are not product network communication; `winget-pkgs#426090` rule: no file under `tools/winget/templates/` changes | PASS |

Post-design re-check: unchanged, PASS.

## Project Structure

### Documentation (this feature)

```text
specs/496-pinned-wingetcreate/
├── spec.md
├── plan.md
├── research.md
├── data-model.md
├── quickstart.md
├── contracts/publish-ps1.md
├── probe/winget_publish_probe.ps1 (+ result_before.txt, result_after.txt)
├── fix-log.md
└── tasks.md
```

### Source Code (repository root)

```text
tools/winget/
├── publish.ps1          # changed: refusal, token order, verified wingetcreate, validate without token
├── wingetcreate-pin.ps1    # new: the pin + Test-WingetCreateFile + Get-VerifiedWingetCreate
└── README.md            # changed: pin, bump procedure, errors
.github/workflows/winget-publish.yml   # changed: secret presence by expression, powershell.exe by full path
```

**Structure Decision**: the helper is a separate dot-sourced file so the probe can test the checks
directly (publish.ps1 ends with `exit`, so it cannot be dot-sourced).

## Complexity Tracking

None.
