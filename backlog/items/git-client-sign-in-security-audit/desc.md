---
title: Git Client security and stability audit of sign-in and password storage
type: bug
status: in-progress
severity: 7
area: git-client
source: manual
who: agent
created: 2026-12-08
updated: 2026-12-08
verified: 2026-12-08 25a60858
effort: L
feature: 458
related: []
depends-on: []
reason: -
---

# Git Client security and stability audit of sign-in and password storage

## Problem

Feature 457 gave the Git Client its own sign-in channel (a named pipe to `tcgitaskpass.exe`), its
own password dialogs, a DPAPI password store with a lock file and recovery of left-over copies, a
*Passwords* page and the *Sign In...* dialog that writes through `git credential approve / reject`
and can set Git Credential Manager in the user's global Git configuration. This is new code that
handles secrets, untrusted input (Git's prompts, a repository's configuration, a store file on
disk, a client on a named pipe) and the user's files (the store, `.gitconfig`). It was reviewed in
the run that built it, but never audited independently as a whole together with the rest of the
plug-in. A defect there can send a password to the wrong server, leave it readable by another
program or user, lose stored passwords, run a program a repository names, or hang / crash the
window.

## Evidence

- New code of 457: `src/common/salgitcred.h`, `src/plugins/gitclient/gccred.cpp`,
  `gcsignin.cpp`, `gcprocess.cpp`, `gcprogress.cpp`, `askpass/tcgitaskpass.cpp`;
  `specs/457-git-sign-in-credentials/` (fix-log: 3 security rounds and 6 review rounds).
- The maintainer's request of 2026-12-08: an independent audit by at least five reviewers of
  separate areas, the password store and its management first; every defect found that concerns
  the Git Client is fixed in the run, whatever its severity - none is left in the backlog.

## Expected

- Independent reviewers (at least five areas: the sign-in channel, the password store, secrets in
  memory and on disk, the Git credential integration, the askpass program, UI and threads, the
  global configuration writes, process and handle hygiene) report findings with a reproduction.
- Every finding concerning the Git Client is fixed in this feature with a test that fails before and
  passes after (saltests, a standalone test or a hidden-desktop probe row), or is shown wrong.
- Refute-first reviews of the fixes until a round finds nothing left to fix.

## Notes

The maintainer asked for this run directly in the session of 2026-12-08 (autonomous, AFK): findings
concerning the Git Client are all fixed here, not added to *Inbox* (this overrides the severity
rule 11 of the implement stop-rules for this item); findings outside the Git Client follow the usual
rule.

## Log

- 2026-12-08 — created (source manual)
- 2026-12-08 — moved to Next position 1
- 2026-12-08 — moved to Next #1 on the maintainer request in the session of 2026-12-08 (autonomous audit run)
- 2026-12-08 — verified at 25a60858: audit by 8 reviewers at 25a60858: about 60 findings, several reproduced (empty SSH passwords, FAT recovery, pipe squat)
- 2026-12-08 — run started, feature 458
