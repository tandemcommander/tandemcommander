---
title: Update check fails behind a shared NAT: GitHub API limits 60 requests per hour
type: improvement
status: open
severity: 4
area: enterprise
source: manual
who: agent
created: 2026-12-13
updated: 2026-12-25
verified: -
effort: M
feature: -
related: []
depends-on: []
reason: -
---

# Update check fails behind a shared NAT: GitHub API limits 60 requests per hour

## Problem

The update check calls `api.github.com` unauthenticated, limited to 60 requests per hour per IP. Behind a corporate NAT or on an RDS host most checks fail and retry hourly; authenticating proxies never work because authentication is disabled on purpose.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §8.

`src/common/salupdcheck.h:42-44`; `src/updcheck.cpp:486-491` (no auth, no redirects); no 403/429 handling found in `updcheck.cpp`; GitHub rate limits: https://docs.github.com/rest/using-the-rest-api/rate-limits-for-the-rest-api

## Expected

The check reads a static manifest (for example `releases/latest/download/<file>` or a file on tandemcommander.org) that is not rate-limited, handles 403/429 with a long back-off, and `PRIVACY.md` names the endpoint in the same change.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — moved to Next
- 2026-12-25 — related item updates-notify-only-for-non-admin-and-multi-session closed: fixed by feature 534; maintainer 2026-12-25
