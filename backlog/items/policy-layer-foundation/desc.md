---
title: Group Policy foundation: policy reader, settings overlay and a probe seam
type: feature
status: open
severity: 6
area: enterprise
source: manual
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: L
feature: -
related: []
depends-on: [enterprise-decide-policy-root-and-semantics]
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

## Approach

Phases A, B, C and H(v1) of §5.3. Mind the traps: handle-to-path tracking for `OpenKeyAux/GetValueAux`, the configuration backup handles must not be overlaid, `LoadSaveToRegistryMutex` across instances.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — depends-on restored: recorded as related by mistake at creation (feature 470)
- 2026-12-13 — moved to Next
