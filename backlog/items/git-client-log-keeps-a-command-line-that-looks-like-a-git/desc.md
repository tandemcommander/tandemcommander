---
title: Git Client log keeps a command line that looks like a Git line before an echo
type: bug
status: open
severity: 2
area: git-client
source: review:458
who: agent
created: 2026-12-08
updated: 2026-12-13
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Git Client log keeps a command line that looks like a Git line before an echo

## Problem

A configured command line in the form of a Git line (remote:, error:, From , a ref update or a progress line) before the shell echo marker keeps its text, and the window status line may show a progress-form line that a later echo hides.

## Evidence

At commit 4a437cd9, `SalGitEchoScanBack` (`src/common/salgitparse.h`) keeps every line of the scan region that has Git's own form. This is feature 458, review round 16, NOTE (G1), measured with Git 2.51.1. The captured stream is `specs/458-git-credential-security-audit/probe/r17/err/G1.err`:

```
git -c $'core.sshCommand=remote: SSHPASS=S3CRET\nnosuch17 -e' ls-remote ssh://127.0.0.1:1/x
```

The first line, `remote: SSHPASS=S3CRET`, stays in all four outputs. In the same way, a here-document line in progress form (`Pin: 31415926`) stays in the text. It can also become the window's status line through `SalGitProgressForStatus`, which is in `src/plugins/gitclient/gcprogress.cpp`.

## Expected

In a scan region only the leading run of Git-own lines stays; the status line takes only lines the window shows unhidden; the first-line case is a documented limit.

## Notes

- **Severity 2:** the leak needs a configured command whose line starts with `remote: `, `error: `, `From `, `To `, a ref-update shape or `<Name>: <digits>`.
- **Moved to the Inbox:** the maintainer decided on 2026-12-08 that findings of severity 1-3 are not fixed inside feature 458.
- **No complete text-only fix:** Git's own lines can come right before a child's output. An example is clone progress before a post-checkout hook's error. The rule "keep only the leading run" is therefore a partial tightening, and the first-line case stays a documented limit (review round 16 NOTE).

## Log

- 2026-12-08 — created (source review:458)
- 2026-12-08 — related item git-client-sign-in-security-audit done in feature 458
- 2026-12-13 — moved to Next
