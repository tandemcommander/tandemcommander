---
title: Enterprise: the permanent policy registry root and policy semantics
type: decision
status: open
severity: 6
area: enterprise
source: manual
who: person
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Enterprise: the permanent policy registry root and policy semantics

## Problem

Group Policy support needs a registry root that customers' GPOs will reference forever, and rules for how policies combine with the user's settings. Every policy item waits on it.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §5.1, §5.3.

Intune refuses ADMX that write under `Software\Policies\Microsoft` (0x80070005). `CSystemPolicies` reads Explorer policies only (`src/salamdr5.cpp:1485-1542`).

## Expected

A recorded decision: the key name; HKLM only or also HKCU; mandatory only or also a `Recommended` subkey; a malformed value ignored or treated most restrictive; start-only reading with a restart note or live refresh; whether the portable edition honours policies and whether a `DisablePortableEdition` policy exists; a constitution II amendment listing the policy root as an identity.

## Question

Which policy root and which semantics?

## Options

- **A (recommended set)** `SOFTWARE\Policies\Tandem Commander` in HKLM and HKCU, HKLM wins; `Recommended` subkey supported; malformed values ignored and shown in diagnostics, allow lists that cannot be read deny; v1 reads at start and shows a restart note on change; the portable edition honours policies; no `DisablePortableEdition` in v1.
- **B** as A but HKLM only (simpler; user-scoped GPOs impossible).
- **C** as A plus full live apply in v1 (M-L more work, rule 421).

## Recommendation

A. The name matches the product's configuration root, has no vendor level (the publisher is a person) and is not under `Policies\Microsoft`.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — moved to Decisions for the maintainer
