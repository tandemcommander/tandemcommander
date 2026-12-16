---
title: No Unreleased changelog section after a release; entries stay in closing reports
type: bug
status: new
severity: 4
area: build-release
source: review:243
who: agent
created: 2026-12-16
updated: 2026-12-16
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# No Unreleased changelog section after a release; entries stay in closing reports

## Problem

After every release `CHANGELOG.md` has no `## [Unreleased]` section: `release.py stamp` turns the
unreleased section into the dated `## [<ver>] — <D>` section and opens no new one. Step 8.5 of
`/tandem-backlog-implement` then never creates the section ("versions are the maintainer's"): it
writes the entry into `specs/NNN-*/closing-report.md` and adds a PERSON line. Nobody moves those
entries, so the next `/tandem-release` finds nothing to release and the entries have to be collected
by hand from the closing reports, where a draft is easy to miss.

## Evidence

- 2026-12-16, at `2c068ca0`: `python tools/release/release.py status 0.6.1` printed
  `refused: inconsistent: CHANGELOG.md has no section above [0.6.0] - nothing to release`
  (`tools/release/release.py`, the check that raises "has no section above"). `git log v0.6.0..HEAD
  -- CHANGELOG.md` was empty although 34 user-visible features (471-506) were finished.
- Every one of their `closing-report.md` files says "no `## [Unreleased]` section" and holds the entry
  text, in four different layouts (fenced, indented, block-quoted, plain).
- `.claude/skills/tandem-backlog-implement/SKILL.md` step 8.5: "No such section -> do not create
  one (versions are the maintainer's)".
- The entries were collected by a script into the section in commit `d84471e7`
  ("CHANGELOG: the [Unreleased] section with the entries of features 471-506") before 0.6.1 could
  be prepared.

## Expected

After a release, the next finished feature's changelog entry lands in `CHANGELOG.md` without a
person moving it, and `/tandem-release` never finds an empty release while drafts exist. Possible
ways (the maintainer chooses):

- A. `release.py stamp` (or the release commit) also opens an empty `## [Unreleased]` above the new
  dated section; `check` / `changelog-history` must accept an empty unreleased section after the
  release.
- B. The implement skill may create the heading `## [Unreleased]` itself (it carries no version or
  date, so no version decision is taken).
- In both cases: `release.py status` / `check` warns about `closing-report.md` drafts of the delta's
  features that are not in `CHANGELOG.md` (today only the skill's step 4.2 looks, by hand).

## Notes

Severity 4: no effect on users, but a release could ship with its notes missing or incomplete.
Not verified: whether `release.py check` accepts an empty `## [Unreleased]` section under a dated one.

## Log

- 2026-12-16 — created (source review:243)
- 2026-12-16 — title shortened to 80 characters
