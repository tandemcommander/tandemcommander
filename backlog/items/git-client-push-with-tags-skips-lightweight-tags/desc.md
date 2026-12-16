---
title: Git Client: Push with tags silently skips a tag created without a message
type: bug
status: in-progress
severity: 5
area: other-plugins
source: manual
who: agent
created: 2026-12-16
updated: 2026-12-16
verified: 2026-12-16 d0e6fec0
effort: M
feature: 507
related: []
depends-on: []
reason: -
---

# Git Client: Push with tags silently skips a tag created without a message

## Problem

A user who creates a tag in the Git Client's *Tag* dialog and leaves the
optional message empty gets a lightweight tag. When they then push the
branch with *Push the branch's annotated tags* checked, the tag is not
pushed - and nothing says so: Git prints `Everything up-to-date` (or only
the branch update) and exits 0, so the push looks successful while the tag
stays local. It happened to the maintainer with the release tag `v0.6.1`
(2026-12-16): the tag never reached GitHub. The two dialogs of one plug-in
do not work together, and the difference between an annotated and a
lightweight tag is not something an ordinary user knows.

## Evidence

At `55cb1f11`, by reading and by measurement:

- `src/plugins/gitclient/gccommands.cpp:2068` (`CM_PUSH` in the frame's
  command handler) and `:1122` (`GcForcePush`): the checkbox adds
  `--follow-tags`; the push is
  `git push --progress --follow-tags --end-of-options <remote> refs/heads/<b>:refs/heads/<rb>`.
  `--follow-tags` pushes only *annotated* tags missing on the remote that
  point at commits reachable from the pushed refs; lightweight tags are
  never pushed by it.
- `src/plugins/gitclient/gcdialogs.cpp:979` (the checkbox, default off) and
  `:1026` / `:1128` (`r->Tags = form.Checked(tags)`).
- `src/plugins/gitclient/gccommands.cpp:2329` (`CM_TAG` / `CM_TAGHERE`):
  an empty message runs `git tag --end-of-options <name> <target>` - a
  lightweight tag; only a message gives `git tag -a` (`:2333`).
- Strings: `src/plugins/gitclient/lang/lang.rc2:618`
  `IDS_G_PUSH_TAGS` "&Push the branch's annotated tags", `:643`
  `IDS_G_TAG_MESSAGE` "&Message (optional; creates an annotated tag):".
- Measured with Git 2.51.1 on scratch repositories (a bare remote and a
  clone), the exact argument list of the dialog:
  - lightweight tag, branch already up to date -> `Everything up-to-date`,
    no tag on the remote, exit 0;
  - annotated tag, branch already up to date -> `* [new tag]`, pushed;
  - annotated tag on a new commit -> branch and tag pushed;
  - lightweight tag on a new commit -> branch pushed, tag not;
  - `git push --tags` for comparison -> lightweight tags pushed.
- The maintainer's repository after the failed attempt: local and remote
  tags equal (17 / 17, newest `v0.6.0`), `.git/refs/tags` changed at
  18:37:54 (the tag deleted again by the maintainer), and
  `git fsck --unreachable --no-reflogs` shows no unreachable `tag` object -
  so the deleted `v0.6.1` was lightweight.
- Other routes that silently push no tag with the checkbox: an annotated
  tag on a commit not reachable from the pushed branch; *Quick sync* on and
  the branch has an upstream (no dialog, `r.Tags` stays false).
- Routes that work: the *Tag* dialog's *Push the tag to the remote*
  (`gccommands.cpp:2342`, explicit `refs/tags/<name>`) and the tag's
  context command *Push tag* (`CM_PUSHTAG`, `:2543`).

## Expected

With *push tags* checked, every tag that the remote does not have and that
points at a commit reachable from the pushed branch is pushed - lightweight
and annotated - by explicit `refs/tags/<name>` refspecs; the push result
names the tags pushed. A tag that is not pushed (a refusal by the remote,
a name clash with a different object on the remote) is reported to the
user, never skipped silently. The checkbox text says what it does in user
terms. A GUI probe on the hidden desktop against a local bare remote shows:
a lightweight tag and an annotated tag on the pushed branch both appear on
the remote after one Push with the checkbox; a tag of another branch does
not; the up-to-date branch case pushes the tags too.

## Approach

- Collect the candidate tags before the push: local `refs/tags/*` whose
  peeled commit is reachable from the pushed local branch
  (`git for-each-ref --merged <branch> refs/tags`), minus those the remote
  already has with the same object (`git ls-remote --tags <remote>`, or the
  push's own dry-run report); push them in the same `git push` as the
  branch so it stays one job. Keep `--follow-tags` out, or keep it only as
  a fallback when the listing fails.
- Never push all tags (`--tags`): unrelated local tags would leak to the
  remote.
- A remote tag of the same name pointing elsewhere: Git rejects it
  (`already exists`); surface that line in the job's result instead of a
  success.
- Consider the quick-sync push (no dialog): whether it should honour a
  remembered tag choice is a question for the maintainer, not part of this
  fix unless decided.
- New or changed UI strings need the two-stage `.slt` refresh in the same
  run (CLAUDE.md, stop-rules §2.13).

## Notes

Severity 5: a function does not work (the checked option pushes nothing)
and a workaround exists (*Push tag*, or a message in the *Tag* dialog);
the silent success is what makes it costly - a release tag can be missing
on GitHub without anyone noticing. The maintainer asked for this item at
position 1 of *Next* on 2026-12-16.

## Log

- 2026-12-16 — created (source manual)
- 2026-12-16 — moved to Next position 1
- 2026-12-16 — verified at d0e6fec0: still present at d0e6fec0: CM_PUSH and GcForcePush add --follow-tags; Git 2.51.1 scratch repos: lightweight tag not pushed (exit 0), explicit refs/tags refspec pushes it
- 2026-12-16 — run started, feature 507
