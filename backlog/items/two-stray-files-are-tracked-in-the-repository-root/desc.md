---
title: Two stray files are tracked in the repository root
type: tech-debt
status: rejected
severity: 0
area: tooling
source: manual
who: agent
created: 2026-12-20
updated: 2026-12-20
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: merged into ci-builds-only-debug-and-runs-none-of-the-build-checks to save runs - one run does the work of both; maintainer 2026-12-20
---

# Two stray files are tracked in the repository root

## Problem

The files `True` and `probe.obj` in the repository root are leftovers of earlier work. They confuse readers of the public repository.

## Evidence

`git ls-files` at f48b4167. `True` came with `ae17da1a`, `probe.obj` with `d855eec6`.

## Expected

Both files are removed after a check that nothing uses them, and `.gitignore` covers stray object files in the root.

## Notes

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

## Log

- 2026-12-20 — created (source manual)
- 2026-12-20 — moved to Next
- 2026-12-20 — moved to Rejected: merged into ci-builds-only-debug-and-runs-none-of-the-build-checks to save runs - one run does the work of both; maintainer 2026-12-20
