---
title: Small leftovers of the third review of feature 535 (release text, linear-bound check, pin check)
type: tech-debt
status: new
severity: 2
area: build-release
source: review:535
who: agent
created: 2026-12-23
updated: 2026-12-23
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Small leftovers of the third review of feature 535 (release text, linear-bound check, pin check)

## Problem

1. The release skill still says in one place that the tracked release notes are the GitHub release body, published as is; since 535 the published text is the file written by `release.py body`, with the hashes. Following only that paragraph would publish without hashes. 2. The check that numbered names are picked in linear time has a bound of 60 s of processor time; a version made slow again took 88 s, so a faster machine could let it pass. 3. A comment in the git checks still names the old bound of 10 s. 4. `RELEASE.md` says the release skill sets eight records; there are nine. 5. A few contrived ways of writing `uses:` or `persist-credentials` in a workflow pass the pin check.

## Evidence

1: `.claude/skills/tandem-release/reference.md` section 3 (lines 218 and 274 are right). 2: `src/saltests/saltests.cpp`, the check after `SalPickNumberedNames` with `LINEAR_COST_LIMIT_MS`; measured by the reviewer: 0.2 s now, 88 s with a linear `LowerBound`. 3: `src/saltests/git458_tests.inc`, comment "SHOULD 3: linear in the text". 4: `backlog/RELEASE.md`, step 2 of the release procedure. 5: `tools/check_workflow_pins.py`: a flow mapping with `uses` and its value on two lines, a block text holding the lines `with:` and `persist-credentials: false`, a second `persist-credentials: true` after the first. All from review 3 in `specs/535-ci-release-checks/fix-log.md`; the reviewer would leave 5 as it is.

## Expected

The texts of 1, 3 and 4 are right; the numbered-names check has a bound of its own of about 20 s; 5 is closed or left on purpose with a line saying so.

## Log

- 2026-12-23 — created (source review:535)
