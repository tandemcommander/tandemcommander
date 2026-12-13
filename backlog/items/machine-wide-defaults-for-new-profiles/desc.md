---
title: Machine-wide defaults for new profiles instead of the every-start config.reg
type: improvement
status: open
severity: 4
area: enterprise
source: manual
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: M
feature: -
related: []
depends-on: [policy-layer-foundation]
reason: -
---

# Machine-wide defaults for new profiles instead of the every-start config.reg

## Problem

The only admin pre-configuration today is a `config.reg` next to the exe (or a user-writable one in `%APPDATA%`) imported at every start, so it overwrites users' changes like a reset, is undocumented for admins and cannot preset the language. The Altap/Open Salamander import offer appears on every fresh profile where an old configuration exists.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §5.2, §10.

`src/salamdr1.cpp:3824-3833`, `src/salamdr2.cpp:3093-3218`; `help/src/hh/salamand/customize_configuration.htm`; import offer `src/salamdr1.cpp:4954-4957`.

## Expected

Recommended policies apply to a fresh profile; a `DefaultConfigurationFile` policy imports a `.reg` only when the user's root does not exist yet; a policy suppresses the import offer; `config.reg` keeps its meaning (constitution II) and the admin guide describes all three.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — depends-on restored: recorded as related by mistake at creation (feature 470)
- 2026-12-13 — moved to Next
