---
title: PR comment guard passes pull requests whose changes it never checked
type: bug
status: open
severity: 3
area: build-release
source: analysis:2026_12_13
who: both
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: S
feature: -
related: [github-repo-housekeeping-091-083, release-provenance-and-pinned-ci-actions]
depends-on: []
reason: -
---

# PR comment guard passes pull requests whose changes it never checked

## Problem

The guard is green while it has checked only part of the pull request: deleted and type-changed
files are left out (`--diff-filter=ACMR`), every non-C/C++ file is skipped, a `synchronize` run
checks only the last push, and code under `#if` branches the fixed defines do not take is
invisible. Its `pull_request_target` + unsafe-checkout acceptance (2026-10-02) assumes a maintainer
applied the label, but `auto-label-author.yml` applies it automatically for two upstream accounts.
The `clang -E` step can `#include` any file readable on the runner and print it to the public log.

## Evidence

Analysis: [Codex](../../../analysis/2026_12_13/analysis_codex_sol_6_2_high_2026_12_13.md) SEC-17; [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-026 (parts 1-3)

Read at 1c165131: `.github/workflows/pr-comments-guard.yml:4-5`, `:68-75`, `:160-163`, `:172`,
`:175-177`, `:243-247`, `:331-337`; `.github/workflows/auto-label-author.yml:4-58`. The
`base.ref` interpolation (`:127`) is not exploitable (a branch of the base repository).

## Expected

Either the three upstream-inherited workflows (auto-label-author, pr-squash-guard,
pr-comments-guard) are removed (the maintainer's choice), or the guard always diffs merge-base..head
with every status, fails on any file outside its contract and when the diff command fails, runs on
`pull_request` (no secrets needed) and refuses absolute or out-of-tree `#include` paths.

## Notes

Severity 3: CI defence in depth with no secrets and a read-only token; nothing merges
automatically. The force-push path ("before" SHA unreachable -> green) and what a hosted runner
exposes through `#include` need measuring on GitHub.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
