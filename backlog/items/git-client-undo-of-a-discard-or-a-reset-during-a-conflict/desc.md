---
title: Git Client: Undo of a discard or a reset during a conflict restores only part
type: bug
status: open
severity: 2
area: git-client
source: review:455
who: agent
created: 2026-12-07
updated: 2026-12-13
verified: -
effort: M
feature: -
related: []
depends-on: []
reason: -
---

# Git Client: Undo of a discard or a reset during a conflict restores only part

## Problem

Edit > Undo in the Git Client reports success in three cases where it brings back only part of
what the operation changed (the work-tree files always come back; nothing is lost):

1. Discard or Remove whose index tree after the operation could not be recorded (an
   `index.lock` held at its end): the files come back, the staged version does not, although
   the tree before the operation holds it.
2. Discard of a conflicted file: the file comes back, the file's unmerged state does not
   (`update-index --unresolve` would bring it back, as the undo of Resolve already does).
3. Undo of Reset Hard that ended a merge in progress: the files and the branch come back,
   `MERGE_HEAD` does not, so the next commit is a plain commit instead of the merge; the reset's
   warning does not say so.

## Evidence

Review round 2 of feature 455 (`specs/455-git-client-audit/fix-log.md`, *Review*, NOTE-1 and
NOTE-2), at `89848640`: `GcUndoEntry` in `src/plugins/gitclient/gcops.cpp` - the index part
(`indexBack`) runs only with both index trees (`SalGitUndoIndexPart`, `src/common/salgitrules.h`),
the discard / remove branch never calls `update-index --unresolve`; `GcReadRefState` reads only
`refs/heads`, `refs/tags` and `HEAD`, so `MERGE_HEAD` is not in the journal. Not measured by a
probe; the reviewer read the code and replayed the Resolve path with Git 2.51.1.

## Expected

- Undo says when it brings back only the files (or brings back the staged version from the
  tree before the operation when that tree is known and the index did not change since).
- Undo of a discarded conflicted file makes it unmerged again.
- Undo of Reset Hard during a merge restores `MERGE_HEAD` (and `MERGE_MSG`), or the reset's
  warning says the merge is ended for good.
- Each with a test failing before and passing after (saltests for the decisions, a probe row).

## Notes

Severity 2: every file comes back and no committed work is touched; the user sees a state that
differs from before the operation (a staged change unstaged, a conflict resolved, a merge
ended). Point 3 changes a UI text (translations refresh) or the journal format (`refs/tandem`
entries).

## Log

- 2026-12-07 — created (source review:455)
- 2026-12-07 — related item git-client-audit-stabilization done in feature 455
- 2026-12-13 — moved to Next
