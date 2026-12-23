---
title: Enterprise: where the administrator guide lives
type: decision
status: open
severity: 4
area: enterprise
source: manual
who: person
created: 2026-12-13
updated: 2026-12-23
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Enterprise: where the administrator guide lives

## Problem

Administrators need one guide (silent switches, MSI properties, detection rules, exit codes, every policy with its GP path, registry value and OMA-URI, security notes). The product ships no manual and the website's sources are not in this repository, so the guide has no home.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §11.

Open decision `help-contents-fails-no-manual-shipped`; the only operator text is `README.md` *Unattended installation*; `help/src/hh/salamand/appendix_grouppolicy.htm` is still Open Salamander branded.

## Expected

A recorded decision naming the guide's location and format, so the guide item can start.

## Question

Where is the administrator guide published?

## Options

- **A - an in-repository `docs/admin/` (Markdown) rendered on GitHub**, linked from README and the release notes.
- **B - tandemcommander.org** (sources outside this repository).
- **C - the manual** (needs the manual shipped first).

## Recommendation

A: versioned with the code, reviewable, generated parts (policy reference) can be checked by `check_policies.py`.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — moved to Decisions for the maintainer
- 2026-12-23 — related item help-contents-fails-no-manual-shipped closed: decided 2026-12-23: the ways to the manual are not shown while none is shipped, done by help-buttons-lead-nowhere-because-no-manual-is-shipped; maintainer
