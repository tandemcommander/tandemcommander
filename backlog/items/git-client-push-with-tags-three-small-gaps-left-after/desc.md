---
title: Git Client: push with tags - three small gaps left after feature 507
type: improvement
status: new
severity: 2
area: other-plugins
source: review:507
who: agent
created: 2026-12-16
updated: 2026-12-16
verified: -
effort: S
feature: -
related: [git-client-should-the-quick-sync-push-also-push-the-tags-of]
depends-on: []
reason: -
---

# Git Client: push with tags - three small gaps left after feature 507

## Problem

Feature 507 made the Git Client's *Push* with *Also push this branch's tags the remote does not
have* push every tag of the branch and name them. Three small gaps remain (review 2 of 507, NOTEs
N-a, N-e, N-f):

1. When the remote refuses the branch as behind while tags of the same push land, the Pull /
   Force Push question takes over and the window goes (`handled` -> `AckRun`): the tags that did
   reach the remote are never named (only Git's output had them). Nothing is lost.
2. With no local branch at all (`CGcPushReq::Branch` empty) the push keeps Git's `--follow-tags`,
   which skips lightweight tags while the checkbox promises "this branch's tags". Practically
   unreachable: the dialog picks a local branch whenever one exists.
3. The two `git for-each-ref` reads in the push step's `Prepare` cannot be cancelled while they run;
   a Cancel is honoured only after them. Matters only in very large repositories.

## Evidence

At 9d91a144:
- 1: `src/plugins/gitclient/gcprogress.cpp` `FinishRun` - a failed run that its own question
  handled is acknowledged (`if (handled) AckRun(run);`) before `TagsPushed` is shown;
  `GcPushAfter` / `GcPushRejectedAsk` in `src/plugins/gitclient/gccommands.cpp` ask Pull / Force.
- 2: `gccommands.cpp` `CM_PUSH`: `bool tagsNamed = r.Tags && !quick && !r.Branch.empty(); if (r.Tags
  && !tagsNamed) a.push_back(L"--follow-tags");`; `GcForcePush`: `if (r.Tags && r.Branch.empty())`.
- 3: `gccommands.cpp` `GcPushTagsStep`: `GcRun(c.Make({L"for-each-ref", ...}))` twice, outside the
  step's cancellable process.
- `specs/507-push-tags-lightweight/fix-log.md`, *Review*, review 2 (N-a, N-e, N-f).

## Expected

1. The question (or the status line after it) says which tags reached the remote, e.g. by naming
   them in the question's text or keeping the note.
2. Either refuse the tags option without a local branch, or name the tags of `HEAD`
   (`--merged=HEAD`) so lightweight tags are pushed there too.
3. The listing runs as a cancellable step (or its process is ended on Cancel).

## Log

- 2026-12-16 — created (source review:507)
