---
title: winget publishing runs an unverified wingetcreate with the publishing token
type: bug
status: in-progress
severity: 5
area: build-release
source: analysis:2026_12_13
who: both
created: 2026-12-13
updated: 2026-12-15
verified: 2026-12-15 96e86b5b
effort: S
feature: 496
related: [release-provenance-and-pinned-ci-actions, winget-records-stale-claims-from-072-audit, winget-readme-names-a-publish-ps1-check-that-does-not-exist]
depends-on: []
reason: -
---

# winget publishing runs an unverified wingetcreate with the publishing token

## Problem

`publish.ps1` takes wingetcreate from PATH, else reuses `%TEMP%\wingetcreate.exe`, else downloads
`https://aka.ms/wingetcreate/latest`, and never verifies the version, the SHA-256 or the Authenticode
signer of what it runs. That process gets `WINGET_PAT` (classic, `public_repo` + `workflow`), which
can write the account's public repositories including release assets. `-SkipSignatureCheck` together
with `-Submit` only warns, so an unverified installer hash can be submitted.

## Evidence

Analysis: [Codex](../../../analysis/2026_12_13/analysis_codex_sol_6_2_high_2026_12_13.md) SEC-06; [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-025, TC-SEC-060 (part 3)

Read at 1c165131: `tools/winget/publish.ps1:82`, `:340-355`, `:363-365`, `:254-255`;
`.github/workflows/winget-publish.yml:84-100` (runs on every published release). On the
maintainer's machine wingetcreate resolves to the WindowsApps alias, so the `%TEMP%` branch is the
CI path (a fresh runner, a floating download). An earlier compromised action in the same job could
put a fake wingetcreate on `GITHUB_PATH`, which is searched first.

## Expected

A pinned wingetcreate release, downloaded into a new private folder, its SHA-256 and Microsoft
Authenticode signer checked just before it runs (also when found on PATH), otherwise the script
fails before the token is read; `-Submit` with `-SkipSignatureCheck` refused. Person part: a token
limited to the winget-pkgs fork (fine-grained, or a bot account) and a protected `release`
environment for the workflow.

## Notes

Severity 5: a release-pipeline weakness that leaks a token able to change release assets; the
updater and winget still check the installer's signature and hash, so not 6. Pinning the hash pins
the wingetcreate version - record the bump procedure in `tools/winget/README.md`.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
- 2026-12-15 — verified at 96e86b5b: probe at 96e86b5b: a fake wingetcreate first on PATH received WINGET_PAT, also with -SkipSignatureCheck -Submit (exit 0)
- 2026-12-15 — run started, feature 496
