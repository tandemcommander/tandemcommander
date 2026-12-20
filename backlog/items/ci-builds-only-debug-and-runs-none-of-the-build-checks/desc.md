---
title: CI builds only Debug and runs none of the build's checks
type: improvement
status: open
severity: 4
area: build-release
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-20
verified: -
effort: M
feature: -
related: [ci-msvc-dev-cmd-action-has-no-node-24-release]
depends-on: []
reason: -
---

# CI builds only Debug and runs none of the build's checks

## Problem

`pr-msbuild.yml` builds Debug Win32 / x64 only; Release x64 (what ships) and the Python guards of
`build.cmd` (`check_encoding.py` and the others) never run on a pull request.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-060 (part 4)

Read at 1c165131: `.github/workflows/pr-msbuild.yml:18`, `:32`.

## Expected

A Release x64 leg and the guards, or a recorded decision that pull-request CI stays a smoke test.

## Notes

No security defect; optional.

2026-12-20: the workflow starts only for pull requests, and work goes straight to `main`, so nothing is checked on the server: GitHub lists 0 runs of `pr-msbuild.yml`. Wanted besides the Release leg: a run on every push to `main`, the guards of `build.cmd` and `saltests` really executed, not only compiled. The ban of `forbid-code-page-windows-file-calls-in-the-core` is then checked as part of the build.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
- 2026-12-20 — extended after the check of the fork comparison, 2026-12-20
- 2026-12-20 — severity 2 -> 4: the workflow has never run, so no check runs on the server at all
