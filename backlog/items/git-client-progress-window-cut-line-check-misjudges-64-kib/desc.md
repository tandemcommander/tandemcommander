---
title: Git Client progress window cut-line check misjudges 64 KiB lines
type: bug
status: open
severity: 1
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

# Git Client progress window cut-line check misjudges 64 KiB lines

## Problem

The window treats any line piece of 64 KiB or more as cut (hiding earlier output with no echo), and a cut line holding an address before its @ keeps the user part of the URL.

## Evidence

salgitprogress.h CSalGitOutputBuffer::Add, the round 17 block (SALGIT_WINDOW_CUT_LINE); review round 17 NOTE 1 and NOTE 2.

## Expected

The reader passes an exact cut flag; a cut line with :// is hidden as in the text path.

## Notes

- **Measured (feature 458 review round 17, at d5cc9426):**
  - **(a) Cut address:** the stderr line `fatal: unable to access 'https://<65,496 x u>:S3CRETTOKEN123@127.0.0.1/x/'` shows `uuu...:S3CRET` in the window. The message hides it.
  - **(b) Uncut long line:** a 70,000-byte stdout line that was not cut hides `Fast-forward` and the diffstat before it.
- **Why severity 1:** (a) needs a user name of about 64 KiB in a URL that the user configured. (b) is cosmetic, and Git itself never prints such lines.
- **Moved to the Inbox:** the maintainer decided on 2026-12-08 that findings of severity 1-3 are not fixed inside feature 458.

## Log

- 2026-12-08 — created (source review:458)
- 2026-12-08 — related item git-client-sign-in-security-audit done in feature 458
- 2026-12-13 — moved to Next
