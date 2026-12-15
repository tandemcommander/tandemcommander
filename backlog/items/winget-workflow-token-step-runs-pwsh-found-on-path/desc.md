---
title: The winget workflow's token step runs a pwsh the runner finds on PATH
type: bug
status: new
severity: 3
area: build-release
source: review:496
who: both
created: 2026-12-15
updated: 2026-12-15
verified: -
effort: S
feature: -
related: [release-provenance-and-pinned-ci-actions]
depends-on: []
reason: -
---

# The winget workflow's token step runs a pwsh the runner finds on PATH

## Problem

The step of `.github/workflows/winget-publish.yml` that carries `WINGET_PAT` runs under `shell: pwsh`, and the runner looks `pwsh` up on PATH, where entries an earlier step added through `GITHUB_PATH` come first. A program planted there by an earlier compromised step would receive the token in its environment before `publish.ps1` (which since feature 496 hands the token only to a verified wingetcreate) even starts. Today only `actions/checkout@v7` runs before that step, so the precondition is a compromised checkout action.

## Evidence

Review of feature 496 (S1), at branch 496-pinned-wingetcreate: `.github/workflows/winget-publish.yml` `defaults: run: shell: pwsh` and the step *Generate, validate and submit manifests* with `WINGET_PAT: ${{ secrets.WINGET_PAT }}` in its `env`. In `actions/runner` `ScriptHandler.cs` the shell is resolved with `WhichUtil.Which(parsed.shellCommand, ..., prependPath)` where `prependPath` joins the `GITHUB_PATH` additions first. Feature 496 started Windows PowerShell inside the step by its full path and corrected the step's comment to state this limit; it did not change the step's shell because a custom `shell:` with an absolute path could not be tested without a run on GitHub (the runner chooses the script file's extension from the shell's name, and a full path may leave the script without `.ps1`).

## Expected

The token-carrying step starts from a shell given by its absolute path (a custom `shell:` such as `C:\Windows\System32\WindowsPowerShell\v1.0\powershell.exe -NoProfile -ExecutionPolicy Bypass -Command ". '{0}'"`, or `C:\Program Files\PowerShell\7\pwsh.exe ...`), checked by one `workflow_dispatch` run without `submit` that the script runs and the manifests are generated; or the token is moved to a job of its own whose only earlier step is a SHA-pinned checkout. The comment in the workflow says which.

## Log

- 2026-12-15 — created (source review:496)
