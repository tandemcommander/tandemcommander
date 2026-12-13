---
title: Request listings in the Intune Enterprise App Catalog, Patch My PC and Scoop
type: person-step
status: open
severity: 3
area: enterprise
source: manual
who: person
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: S
feature: -
related: []
depends-on: [msi-installer-build]
reason: -
---

# Request listings in the Intune Enterprise App Catalog, Patch My PC and Scoop

## Problem

Enterprises find third-party apps through the Intune Enterprise App Catalog, Patch My PC and package managers; Tandem Commander is in none of them except winget.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §4.4.

Enterprise App Management: https://learn.microsoft.com/intune/app-management/deployment/enterprise-app-management ; Patch My PC requests: https://docs.patchmypc.com/patch-my-pc-publisher/manage/about-tab/application-request

## Expected

Requests filed and their state recorded in the log.

## Steps

- [ ] Request the Intune Enterprise App Catalog listing through the Microsoft Feedback Portal (publisher, name, download URL) → a request id is recorded.
- [ ] File a Patch My PC Ideas Portal request with the installer URL, previous-version URL, release notes and silent switches → link recorded.
- [ ] Submit the portable ZIP to Scoop Extras (manifest PR) → PR link recorded.
- [ ] Decide on a Chocolatey community package → decision recorded.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — depends-on restored: recorded as related by mistake at creation (feature 470)
- 2026-12-13 — moved to Person steps
