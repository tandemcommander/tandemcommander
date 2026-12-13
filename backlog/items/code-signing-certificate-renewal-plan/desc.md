---
title: Plan the signing-certificate renewal so installed copies keep updating
type: improvement
status: new
severity: 5
area: enterprise
source: manual
who: both
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Plan the signing-certificate renewal so installed copies keep updating

## Problem

The update check accepts only pinned signer thumbprints. If the renewed certificate (the current one expires 2027-08-03) signs a release before a release carrying its thumbprint is installed, every installed copy refuses the new installer. The comment next to the thumbprint also has day and month swapped.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §8, §9 item 5.

`src/common/salupdinstall.h:200-202` (thumbprints; comment at :201 says 2027-03-08); `backlog/RELEASE.md:164` (expiry 2027-08-03).

## Expected

`backlog/RELEASE.md` has a dated renewal step (order the certificate, ship its thumbprint in a release at least one cycle before first use); the comment is correct; the admin guide documents the exact AppLocker/WDAC publisher rule and what changes at renewal.

## Notes

The person's part is buying and installing the certificate.

## Log

- 2026-12-13 — created (source manual)
