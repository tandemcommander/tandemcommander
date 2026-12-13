---
title: Git Client log ends a quoted command early at a quote or end text inside it
type: bug
status: open
severity: 3
area: git-client
source: review:458
who: agent
created: 2026-12-08
updated: 2026-12-13
verified: -
effort: M
feature: -
related: []
depends-on: []
reason: -
---

# Git Client log ends a quoted command early at a quote or end text inside it

## Problem

The quoted command in a Git error:/fatal:/warning: line is taken as ended at a single quote inside double quotes or at a line that ends with Git own end text, so the next lines of the command (a secret) are shown.

## Evidence

At commit 4a437cd9, `SalGitEchoPhraseEnd` (`src/common/salgitparse.h`) has two weaknesses. Its parity check counts only single quotes, and it takes Git's end text as the phrase's end wherever that text appears. This is feature 458, review round 16, MUST 3 (G5), plus round 17's F1, measured with Git 2.51.1. The captured streams are `specs/458-git-credential-security-audit/probe/r17/err/G5.err` and `F1.err`; the F1 script is `probe/r17/fe.sh`.

- **G5:**
  ```
  git -c $'filter.x.clean=echo "it won\' failed" >/dev/null\nexport T=S3CRET\nexit 3' add b.dat
  ```
  Git prints `error: external filter 'echo "it won' failed" >/dev/null`, then `export T=S3CRET` and `exit 3' failed 3`. The phrase is taken as ended on its first line, so the secret line is shown in all four outputs.
- **F1:** a line of a here-document in the command ends exactly with Git's text (`x' failed`). The lines after it are shown.

## Expected

The phrase ends only where Git ends it; the lines of the command after a false end stay hidden.

## Notes

- **Severity 3:** the secret must be in a configured filter, hook or helper command that the user or the repository's trusted configuration sets, and that command must contain Git's quote or end text.
- **Moved to the Inbox:** the maintainer decided on 2026-12-08 that findings of severity 1-3 are not fixed inside feature 458.
- **Possible fix:** accept an end only where the rest of the line is exactly Git's format tail (`' failed` followed by the end of the line or ` <number>` and the end of the line). After such a phrase, keep hiding the following lines up to the next line that is Git's own, because the exact tail alone does not stop F1.

## Log

- 2026-12-08 — created (source review:458)
- 2026-12-08 — related item git-client-sign-in-security-audit done in feature 458
- 2026-12-13 — moved to Next
