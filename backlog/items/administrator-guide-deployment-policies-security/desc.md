---
title: Administrator guide: deployment, policies and security review answers
type: improvement
status: open
severity: 5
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

# Administrator guide: deployment, policies and security review answers

## Problem

Administrators and security teams have no guide: silent switches, detection rules and exit codes for Intune/SCCM, MSI properties, every policy with GP path, registry value and OMA-URI, the ADMX replace procedure in Intune, AppLocker/WDAC publisher rules, Defender ASR and Controlled Folder Access notes, network endpoints, stored data and crash-report contents, FSLogix exclusions, the support policy and the GPL position for internal use.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §3, §4.4, §5.4, §9, §10.

`README.md:36-55`; `specs/447-installer-silent-simple/contracts/installer-command-line.md`; `PRIVACY.md`.

## Expected

The guide exists where decided, starts with today's Inno deployment (usable before MSI and policies exist), and its policy reference is generated from the catalog once policies ship.

## Decisions

- The guide is Markdown in `docs/admin/` of this repository, linked from the README and the release notes - it is versioned with the code and its policy reference can be generated and checked (2026-12-25)
- Supported platforms of the enterprise channel: Windows 11 and Windows Server 2025; Server 2022 and Windows 10 LTSC 2021 are evaluated after the policy foundation ships (2026-12-25)
- The guide holds a sample App Control (WDAC) policy for the signed plug-ins (2026-12-25)

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — depends-on restored: recorded as related by mistake at creation (feature 470)
- 2026-12-13 — moved to Next
- 2026-12-25 — maintainer decisions of 2026-12-25 recorded
- 2026-12-25 — dependency enterprise-decide-admin-guide-home closed: docs/admin/ (Markdown) in the repository, linked from the README and the release notes
