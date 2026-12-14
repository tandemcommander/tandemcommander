---
title: Git Client trust scan misses a hook whose name differs only in letter case
type: bug
status: in-progress
severity: 7
area: git-client
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-14
verified: 2026-12-14 976e6462
effort: S
feature: 483
related: [git-client-trust-value-is-a-32-bit-hash-and-a-hook-is]
depends-on: []
reason: -
---

# Git Client trust scan misses a hook whose name differs only in letter case

## Problem

`SalGitIsHookFile` compares a hooks-folder file name case-sensitively with Git's lower-case hook
names. Git for Windows (on case-insensitive NTFS) runs `.git/hooks/Post-Checkout` as the
post-checkout hook, but the trust scan reports nothing. A repository handed over with its .git
folder (an archive, a copy, a share) then opens trusted without the trust question, and the hook
runs at the next Switch, Commit or Pull - Open Safely is bypassed.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-008

Verified at 1c165131: `src/common/salgitrules.h:283-299` `SalGitIsHookFile` (`stem == k` and the
`.sample` test case-sensitive); `src/plugins/gitclient/gcgit.cpp:511-551` `GcListHooks` (the on-disk
name from `FindFirstFileW`); `gcdialogs.cpp` `GcAddRepoTab` (no findings = trusted, no question).
Measured on Git for Windows 2.51.1: `.git/hooks/Post-Checkout` ran on `git checkout`; Unicode
look-alikes (U+017F, U+0131) are not folded by NTFS and did not run, so ASCII folding is enough.

## Expected

Hook names and the `.sample` suffix are compared ASCII case-insensitively, so `Post-Checkout`,
`PRE-COMMIT.EXE` and the like are findings; saltests rows for mixed-case names, `X.SAMPLE` and
`.exe`; a probe row: a mixed-case hook brings the trust question back.

## Notes

Severity 7 rather than 8: code execution, but the repository must arrive with its .git folder (a
clone carries no hooks), and Git on the command line would run the hook too - the defect is that the
plug-in's protection promise fails. Optional rider, severity 1: add `merge.guitool`, `diff.guitool`
and `mergetool.guiDefault` to the exact key list for completeness (no reachable exploit).

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
- 2026-12-14 — verified at 976e6462: present at 976e6462: SalGitIsHookFile(Post-Checkout)=0, PRE-COMMIT.EXE=0, findings 0; Git 2.51.1 ran .git/hooks/Post-Checkout on checkout
- 2026-12-14 — run started, feature 483
