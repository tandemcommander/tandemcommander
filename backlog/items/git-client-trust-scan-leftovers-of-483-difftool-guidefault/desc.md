---
title: Git Client trust scan leftovers of 483: difftool.guiDefault, probe case, guiDefault text
type: tech-debt
status: new
severity: 1
area: git-client
source: review:483
who: agent
created: 2026-12-14
updated: 2026-12-14
verified: -
effort: S
feature: -
related: [git-client-trust-value-is-a-32-bit-hash-and-a-hook-is]
depends-on: []
reason: -
---

# Git Client trust scan leftovers of 483: difftool.guiDefault, probe case, guiDefault text

## Problem

Three severity-1 notes of the refute-first review of feature 483 (the trust scan sees a hook named
in any letter case), none with a reachable effect:

- the rider of 483 made `mergetool.guiDefault` a trust finding, but Git also reads
  `difftool.guiDefault` (`git-mergetool--lib`, `get_gui_default`) - not a finding; the plug-in never
  runs difftool and the key names no program;
- the probe row HOOK-MIXED compares the trust question's list with PowerShell `-like` (ignores
  case), so it would also pass if the dialog showed `Hook: post-checkout` instead of the on-disk
  `Post-Checkout` (the saltests row and the probe's log do prove the on-disk name);
- the trust question shows `mergetool.guiDefault = true` as "An external diff or merge program:
  true" (the `mergetool.` prefix maps to `IDS_TR_DIFFEXT`) - a value that is not a program.

## Evidence

Review 1 of feature 483, `specs/483-git-hook-name-case/fix-log.md` section *Review* (at the commit
that closed 483 on `main`): `src/common/salgitrules.h` `SalGitIsProgramKey` exact list (483 added
`merge.guitool`, `diff.guitool`, `mergetool.guidefault`);
`specs/483-git-hook-name-case/probe/probe483.ps1` row loop (`$q -like ('*{list:*Hook: ' + ...)`);
`src/plugins/gitclient/gcdialogs.cpp` `GcFindingTextAt` (`mergetool.` → `IDS_TR_DIFFEXT`).

## Expected

`difftool.guiDefault` is a finding like `mergetool.guiDefault` (saltests row); the probe row uses
`-clike` so it proves the on-disk spelling; a `*.guiDefault` finding is shown as a key = value line
(`IDS_TR_OTHER`) rather than as an external program - or the maintainer decides the text is fine.

## Notes

Severity 1: no exploit, no wrong decision - completeness and wording only. Filed by the maintainer's
rule for review rounds with only severity 1-3 findings (Inbox, not fixed in the run).

## Log

- 2026-12-14 — created (source review:483)
