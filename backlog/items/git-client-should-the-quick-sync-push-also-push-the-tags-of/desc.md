---
title: Git Client: should the quick-sync push also push the tags of the branch
type: decision
status: new
severity: 2
area: other-plugins
source: leftover:507
who: person
created: 2026-12-16
updated: 2026-12-16
verified: -
effort: -
feature: -
related: []
depends-on: []
reason: -
---

# Git Client: should the quick-sync push also push the tags of the branch

## Problem

With *Quick sync* on (the Git Client's option) and a branch that has an upstream, *Push* runs at
once without the Push dialog, so its *Also push this branch's tags the remote does not have*
checkbox is never offered and no tag is pushed. Feature 507 made the checkbox push every tag of the
branch (lightweight too) but left the quick-sync push unchanged, because the backlog item said
whether quick sync should honour a remembered tag choice is the maintainer's question.

## Evidence

- `src/plugins/gitclient/gccommands.cpp`, `CM_PUSH` (at 9d91a144): `bool quick =
  GcConfigGet().Options.QuickSync && lr != nullptr && !lr->Upstream.empty() && branch ==
  repo->HeadBranch;` - with `quick` the dialog is skipped and `CGcPushReq::Tags` stays `false`;
  `tagsNamed = r.Tags && !quick && !r.Branch.empty()`.
- `src/plugins/gitclient/gcdialogs.cpp` `GcPushDialog`: the checkbox `IDS_G_PUSH_TAGS` starts
  unchecked every time (no remembered choice).
- Feature 507 spec, *Clarifications*: "whether quick sync should remember a tag choice is the
  maintainer's question (the item says so) and is not part of this feature";
  `specs/507-push-tags-lightweight/fix-log.md`, *Review*, review 1 N6.

## Expected

The maintainer chooses one option below; if it is B or C, a follow-up item implements it with
feature 507's tag step (`GcPushTagsStep`).

## Question

Should the quick-sync push (no dialog) push the branch's tags the remote does not have?

## Options

- **A - keep it as it is.** Quick sync pushes only the branch; tags are pushed with the Push dialog
  (quick sync off), *Push Tag*, or the New Tag dialog's push. Nothing changes; a user who relies on
  quick sync and makes tags has to push them separately.
- **B - remember the checkbox.** The Push dialog stores the last state of its tags checkbox (per
  repository or globally) and the quick-sync push uses it. Tags go out without a dialog; a
  remembered "on" also pushes tags the user did not mean to publish (fetched from another remote,
  private markers) and can fail the quick push on a tag clash.
- **C - a separate option.** A Git Client option "Quick sync also pushes the branch's tags"
  (default off). Explicit, but one more setting.

## Recommendation

A, unless users ask for it: publishing tags is deliberate, and a quick push that silently starts
publishing every local tag of the branch (or fails on a clash) would surprise more than it helps.

## Log

- 2026-12-16 — created (source leftover:507)
