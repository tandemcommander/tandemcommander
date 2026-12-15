---
title: Git Client trust decision goes stale when the config changes in an open tab
type: bug
status: blocked
severity: 5
area: git-client
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-15
verified: -
effort: M
feature: -
related: [git-client-trust-value-is-a-32-bit-hash-and-a-hook-is, git-client-review-round-4-leftovers-cut-output-temp-copies]
depends-on: []
reason: review rejected the fix with MUST findings three times: the include stamp that replaced the full scan per batch is bypassed by a symlinked include and a redirected gitdir - next run: full scan again for tabs opened safely, see fix-log (feature 493, branch 493-git-trust-stale)
---

# Git Client trust decision goes stale when the config changes in an open tab

## Problem

A tab's trust is decided once, when it opens. A tab with no findings, or a trusted one, runs every
later command without the untrusted switches: a key added afterwards (for example `core.fsmonitor`
in .git/config, or new keys in a trusted include of a work-tree file after a pull) runs its program
at the next automatic refresh, with no question. An untrusted tab without includes is never
rescanned, so new filter, textconv or sshCommand keys are not switched off. The band's *Trust*
button shows and stores the open-time findings, not the ones found later.

## Evidence

Analysis: [Codex](../../../analysis/2026_12_13/analysis_codex_sol_6_2_high_2026_12_13.md) SEC-05

Verified at 1c165131: `src/plugins/gitclient/gcdialogs.cpp` `GcAddRepoTab` (around `:366-392`);
`gcgit.cpp:787` `GcTrustRecheck` (returns early unless untrusted and live); `gcprocess.cpp:164`
`GcFullArgs` (the fsmonitor / hooksPath / ext switches only when untrusted); `gcwatch.cpp:58-67` (a
config change refreshes the tab; hooks changes are ignored); `gccommands.cpp:1649` `CM_B_TRUST`
(hashes the open-time findings). Measured: Git 2.51.1 runs a local `core.fsmonitor` program on the
plug-in's status command line and does not with `-c core.fsmonitor=false`.

## Expected

A change to the effective local configuration (config, config.worktree, included files) or to the
hooks folder is noticed before the next command of any tab (for example a cheap stamp of those
files checked before a refresh and job steps, with a full rescan on change); new findings drop the
tab to Open Safely or bring the question back and are never run silently; the *Trust* button shows
the current findings and hashes exactly what it showed.

## Notes

Severity 5: route (a) needs someone else able to write the repository's .git (a shared or network
repository); route (b) is remote but needs a trusted work-tree include. A reopen asks again, so the
gap lasts one session. A full rescan per tab is costly (455 kept it for untrusted tabs with
includes); measure a change detector on a large repository with submodules.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
- 2026-12-15 — blocked: review rejected the fix with MUST findings three times: the include stamp that replaced the full scan per batch is bypassed by a symlinked include and a redirected gitdir - next run: full scan again for tabs opened safely, see fix-log (feature 493, branch 493-git-trust-stale)
