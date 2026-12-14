---
title: Git Client trust value is a 32-bit hash and a hook is compared by size and time only
type: bug
status: open
severity: 4
area: git-client
source: review:455
who: agent
created: 2026-12-07
updated: 2026-12-14
verified: -
effort: M
feature: -
related: [git-client-trust-decision-goes-stale-when-the-config-changes]
depends-on: []
reason: -
---

# Git Client trust value is a 32-bit hash and a hook is compared by size and time only

## Problem

Feature 455 (S4) promised that a replaced hook changes the repository's trust value, so the trust
question comes again. Two gaps remain for someone who can write to a trusted repository's `.git`
(a shared or network repository, or one accepted through the ownership question):

- a hook's finding is only `<size>:<modification time>` - a hook replaced by another file of the
  same size, with its old time copied back (`touch -r`), keeps the value and runs without a question;
- the stored trust value is FNV-1a 32-bit over the findings - a new program key with a free-text
  value can be chosen to give the stored value (a brute-force search takes seconds).

## Evidence

- `src/plugins/gitclient/gcgit.cpp`, `GcListHooks` (at `7b05b1f0`): the value is built with
  `sprintf_s(v, "%llu:%08lx%08lx", size, ftLastWriteTime.dwHighDateTime, dwLowDateTime)`.
- `src/common/salgitrules.h`, `SalGitTrustHash`: FNV-1a 32-bit, returns `uint32_t`; stored as
  `CGcRepoSettings::Trust` (a DWORD in the registry).
- Found by review round 4 of the Git Client (2026-12-07, reviewer D, finding F2), confirmed by code.
- Not fixed in round 4: it changes the stored format of the trust answer (a registry value and its
  migration), which is more than a stabilisation fix.

## Expected

- A hook's finding includes a digest of its content (SHA-256 through BCrypt, read under a size cap;
  a hook over the cap is a finding of its own).
- The trust answer is a 256-bit digest of the canonical findings list; the old 32-bit value is still
  read so that a repository trusted before is asked once more at most (never silently trusted).
- saltests: two finding sets that differ only in a hook's content give different trust values; a
  probe row with a same-size, same-time hook replacement brings the question back.

## Notes

Severity 4: wrong behaviour on an unusual path - it needs write access to a trusted repository's
Git folder. Related to the 455 S4 fix (`specs/455-git-client-audit/fix-log.md`).

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-055 - its 32-bit FNV-1a part is this item, with the same remedy; still present
at 1c165131 (`src/common/salgitrules.h:333` `SalGitTrustHash`). The other trust defects of the same
analyses are separate items (the letter case of hook names; the decision going stale).

## Log

- 2026-12-07 — created (source review:455)
- 2026-12-13 — extended from analysis:2026_12_13 (TC-SEC-055)
- 2026-12-13 — relations from analysis:2026_12_13
- 2026-12-13 — moved to Next
- 2026-12-14 — related item git-client-trust-scan-misses-a-hook-named-in-another-case done in feature 483
