---
title: PRIVACY.md: Git Client switch / checkout in an LFS repo or partial clone downloads
type: decision
status: new
severity: 3
area: privacy-security
source: review:449
who: person
created: 2026-12-07
updated: 2026-12-07
verified: -
effort: -
feature: -
related: []
depends-on: []
reason: -
---

# PRIVACY.md: Git Client switch / checkout in an LFS repo or partial clone downloads

## Problem

`PRIVACY.md` (*Git Client*) says Git connects to remote servers "when you fetch, pull, push or
clone, and Git LFS when you fetch, pull or push large files". Reviewer R1 of the 2026-12-07
audit (backlog item `git-client-audit-stabilization`) found that more actions can reach the
network: Switch / Checkout / Reset / Discard in a Git LFS repository (the LFS smudge filter
downloads missing large files) and in a partial clone (Git fetches missing blobs lazily on a
write command; reads are guarded by `GIT_NO_LAZY_FETCH` and `protocol.allow=never`). It is the
same behaviour as running those Git commands by hand, but the public claim does not name it.

## Evidence

`PRIVACY.md` lines ~439-450 at `1bc9bf6e` (the *Git Client* bullet).
`backlog/items/git-client-audit-stabilization/evidence/review-R1.md`, F7 third bullet, and F3
(the read guard). `src/plugins/gitclient/gcprocess.cpp:141-147` (the protocol guard is applied
to read runs only).

## Expected

The maintainer chooses how the claim and the behaviour match; the chosen option is done (by
the maintainer or a later run).

## Question

Should `PRIVACY.md` name the write actions that can download (LFS content, partial-clone
blobs), or should the plug-in block network access for those actions?

## Options

- **A - amend the claim.** Add one sentence: switching branches, checking out, resetting or
  discarding in a Git LFS repository or a partial clone can download the missing content from
  the remote, as the same Git command does. No behaviour change.
- **B - block it.** Pass `protocol.allow=never` / `GIT_NO_LAZY_FETCH` and `GIT_LFS_SKIP_SMUDGE`
  on write commands. Costs: a checkout in an LFS repository leaves pointer files instead of
  content, and a checkout in a partial clone fails - users would have to fetch by hand.

## Recommendation

A: the behaviour is Git's own and expected by users of LFS and partial clones; the claim only
needs to say so.

## Log

- 2026-12-07 — created (source review:449)
- 2026-12-07 — related item git-client-audit-stabilization done in feature 455
