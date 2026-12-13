---
title: Git Client clones submodules by default even with a Git below the security floor
type: improvement
status: open
severity: 4
area: git-client
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Git Client clones submodules by default even with a Git below the security floor

## Problem

The Clone dialog has *Clone submodules too* ticked by default and accepts Git from 2.41; the warning
about a Git below the 2.45.1 floor appears only after a repository tab is added, never before a
clone. A first clone of a malicious repository with Git 2.41-2.45.0 is exposed to CVE-2024-32002
(case-insensitive file system, symlinked submodule, a hook runs during `clone --recurse-submodules`)
without any warning.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-055 (clone part)

Verified at 1c165131: `src/plugins/gitclient/gcdialogs.cpp:572` (`IDS_G_CLONE_RECURSE` default on),
`:634` (`--recurse-submodules`); `src/common/salgitparse.h:203-208` (minimum 2.41, safe 2.45.1);
`IDS_E_GITFLOOR` only on the tab-added path (around `gcdialogs.cpp:465`). Measured on Git 2.51.1:
`-C parentDir` is harmless (clone does not read an enclosing repository's configuration).

## Expected

Below the floor, the Clone dialog says so and the submodule option is off or refused; the floor
value is reviewed against later clone-time Git advisories.

## Notes

Severity 4: the vulnerability is in Git; the plug-in adds defence in depth. Needs checking which
later Git for Windows advisories affect clone on Windows (to settle the floor value).

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
