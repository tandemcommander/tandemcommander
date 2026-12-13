---
title: Git Client log shows a configured command when its last line starts with remote:
type: bug
status: open
severity: 3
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

# Git Client log shows a configured command when its last line starts with remote:

## Problem

A configured command whose last line starts with remote: is not recognised as a shell echo, so its earlier lines (a secret) reach the log, the message and the progress window.

## Evidence

At commit 4a437cd9, `SalGitShellEchoMarker` (`src/common/salgitparse.h`) returns "no marker" for any line that starts with `remote: `, so `SalGitEchoScanBack` never runs for it. This is feature 458, review round 16, MUST 2, measured with Git 2.51.1 and bash. The captured stream is `specs/458-git-credential-security-audit/probe/r17/err/G3.err`:

```
git -c $'core.sshCommand=export SSHPASS=S3CRET\nremote: x' ls-remote ssh://127.0.0.1:1/x
```

It prints `export SSHPASS=S3CRET` and then `remote: x: line 2: remote:: command not found`. The secret reaches `SalGitRedact`, `SalGitLogExcerpt`, `SalGitRunMessage` and the progress window.

## Expected

A remote: line that carries an echo marker hides the earlier lines of the stream; server hook errors stay readable.

## Notes

- **Severity 3:** the secret must be in a configured command that the user or the repository's trusted configuration sets, and that command's last line must start with `remote: `.
- **Moved to the Inbox:** the maintainer decided on 2026-12-08 that findings of severity 1-3 are not fixed inside feature 458.
- **Trap when fixing:** a push with `--progress` prints `Delta compression using up to N threads` and `Total N (delta N)` before the server's `remote: ` lines. These are not Git's own form today. They must be taken as Git's own lines, or a server hook's error stops being readable.
- **Test:** TestGit458-style saltests rows over G3, plus the round 13 matrix generator `probe/r13/matrix.sh` + `mkmatrix.py` extended with this dimension.

## Log

- 2026-12-08 — created (source review:458)
- 2026-12-08 — related item git-client-sign-in-security-audit done in feature 458
- 2026-12-13 — moved to Next
