---
title: Release signing passes files whose signature has no timestamp
type: bug
status: open
severity: 4
area: build-release
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: S
feature: -
related: [code-signing-certificate-renewal-plan, release-provenance-and-pinned-ci-actions]
depends-on: []
reason: -
---

# Release signing passes files whose signature has no timestamp

## Problem

`sign_release.ps1` accepts a file as verified when `Get-AuthenticodeSignature` is Valid and the
thumbprint matches. If signtool signs but the timestamp server fails (exit 2, "Signing succeeded,
but an error occurred while attempting to timestamp"), the retries run out, yet the final pass
counts the file verified and the run exits 0; later runs skip the file as already signed.
`release.py artifacts` only checks the status. Such signatures become invalid when the certificate
expires on 2027-08-03.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-045 (signing part: "TimeStamperCertificate never checked")

Read at 1c165131 (not measured): `tools/codesign/sign_release.ps1:124-145` `Test-SignedByCurrent`,
`:272-336` (retry; the failed-file list is not used for the exit code), `:373-393` (final pass);
`tools/release/release.py:1306-1401`; `setup/build_setup.cmd` (the installer is signed through ISCC,
no check). Not defects: the HTTP timestamp URL (RFC 3161 tokens are signed by the TSA) and the
`/sha1` store lookup.

## Expected

`Test-SignedByCurrent` also requires a timestamp countersignature, so an untimestamped file is
re-signed; `VerifyOnly` and `release.py artifacts --deep` fail on a missing timestamp, also for the
installer and the portable ZIP content. Optionally anchor the Microsoft exemption (the exact `O=` in
the parsed subject, runtime names only).

## Notes

Measuring signtool's exit and the file state with an unreachable timestamp server would confirm the path.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
