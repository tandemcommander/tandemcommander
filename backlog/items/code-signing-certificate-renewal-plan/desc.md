---
title: Plan the signing-certificate renewal so installed copies keep updating
type: improvement
status: rejected
severity: 5
area: enterprise
source: manual
who: both
created: 2026-12-13
updated: 2026-12-20
verified: -
effort: S
feature: -
related: [release-signing-passes-files-whose-signature-lacks-timestamp]
depends-on: []
reason: merged into ci-builds-only-debug-and-runs-none-of-the-build-checks to save runs - one run does the work of both; maintainer 2026-12-20
---

# Plan the signing-certificate renewal so installed copies keep updating

## Problem

The update check accepts only pinned signer thumbprints. If the renewed certificate (the current one expires 2027-08-03) signs a release before a release carrying its thumbprint is installed, every installed copy refuses the new installer. The comment next to the thumbprint also has day and month swapped.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §8, §9 item 5.

`src/common/salupdinstall.h:200-202` (thumbprints; comment at :201 says 2027-03-08); `backlog/RELEASE.md:164` (expiry 2027-08-03).

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-045 (updater part)

Verified at 1c165131 (2026-12-13): the updater pins signers by SHA-1 thumbprint
(`src/updinstall.cpp:545`, list `src/common/salupdinstall.h:200-202`) and checks no revocation
(`:527-531`, `WTD_REVOKE_NONE` - deliberate in 420, no network:
`specs/420-auto-update-install/contracts/download-and-verification.md` D4, `research.md:33`).
For the plan:
- Document in the renewal and compromise procedure that a stolen key is disowned only by a release
  that drops its pin - revocation never reaches installed copies.
- Decide whether to check revocation online with a soft fail (then `PRIVACY.md` lists the CRL /
  OCSP traffic in the same change) or never (documented).
- Optionally pin by SHA-256 when the list next changes (`check_update_pin.py`, `codesign.cfg`);
  a SHA-1 second preimage on a CA-issued certificate is not a practical attack - scanner hygiene.
Abusing the missing revocation check needs both a stolen key and control of the GitHub release
(the installer's SHA-256 comes from the GitHub API).

## Expected

`backlog/RELEASE.md` has a dated renewal step (order the certificate, ship its thumbprint in a release at least one cycle before first use); the comment is correct; the admin guide documents the exact AppLocker/WDAC publisher rule and what changes at renewal.

## Notes

The person's part is buying and installing the certificate.

2026-12-20: the end date 2027-08-03 was read from the signature of the released 0.6.1 installer; the comment in `salupdinstall.h` is the wrong one.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — extended from analysis:2026_12_13 (TC-SEC-045)
- 2026-12-13 — relations from analysis:2026_12_13
- 2026-12-13 — moved to Next
- 2026-12-20 — extended after the check of the fork comparison, 2026-12-20
- 2026-12-20 — moved to Rejected: merged into ci-builds-only-debug-and-runs-none-of-the-build-checks to save runs - one run does the work of both; maintainer 2026-12-20
