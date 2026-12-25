---
title: Group Policy foundation: policy reader, settings overlay and a probe seam
type: feature
status: open
severity: 6
area: enterprise
source: manual
who: agent
created: 2026-12-13
updated: 2026-12-25
verified: -
effort: L
feature: -
related: []
depends-on: []
reason: -
---

# Group Policy foundation: policy reader, settings overlay and a probe seam

## Problem

The program reads no policy of its own, so administrators cannot enforce any setting. Every policy feature needs one reader and one place where policy values override the user's configuration without ever being written into it.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §5.2, §5.3.

Funnel `src/salamdr2.cpp:2392-2448`; `LoadConfig` `src/mainwnd2.cpp:3063-4776` applies while reading; reglib maps HKCU to the portable hive `src/reglib/src/registry.cpp:97-100`; Debug seam precedent `src/salamdr5.cpp:1492-1500` (445).

## Expected

A header-only `src/common/salpolicy.h` (table + pure rules, `saltests`) and a reader of the real HKLM/HKCU policy keys (also in the portable edition) loaded before the early language read; a funnel overlay where mandatory values win and are never written back, recommended values fill only absent ones, list keys are not cleared; a Debug-only seam for probes; a CLAUDE.md standing rule and the 343 rule's exception; no user-visible change without a policy.

## Decisions

- Policies live in `SOFTWARE\Policies\Tandem Commander` in HKLM and HKCU, HKLM wins - the root is permanent, it matches the product's configuration root and is not under `Policies\Microsoft`, which Intune refuses (2026-12-25)
- A `Recommended` subkey is supported: its values fill only settings the user has not set (2026-12-25)
- A malformed value is ignored and shown in the diagnostics; an allow list that cannot be read denies (2026-12-25)
- Version 1 reads the policies at start and shows a restart note when they change; no live apply (2026-12-25)
- The portable edition honours policies; there is no `DisablePortableEdition` policy in version 1 (2026-12-25)
- The amendment of constitution II that lists the policy root as an identity is part of this item (2026-12-25)
- Rows that need elevation or real HKLM policies run in Windows Sandbox by scripts the agent writes; the maintainer runs them (2026-12-25)

## Approach

Phases A, B, C and H(v1) of §5.3. Mind the traps: handle-to-path tracking for `OpenKeyAux/GetValueAux`, the configuration backup handles must not be overlaid, `LoadSaveToRegistryMutex` across instances.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — depends-on restored: recorded as related by mistake at creation (feature 470)
- 2026-12-13 — moved to Next
- 2026-12-25 — maintainer decisions of 2026-12-25 recorded
- 2026-12-25 — dependency enterprise-decide-policy-root-and-semantics closed: SOFTWARE\Policies\Tandem Commander in HKLM and HKCU, HKLM wins; Recommended subkey; malformed values ignored and shown, unreadable allow lists deny; read at start with a restart note; the portable edition honours policies; the Mark of the Web is propagated always, without a policy
