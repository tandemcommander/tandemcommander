---
title: On a shared host another user can hang the program at start via a global mutex
type: bug
status: in-progress
severity: 6
area: enterprise
source: manual
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: 2026-12-13 cae5f3ca
effort: S
feature: 473
related: []
depends-on: []
reason: -
---

# On a shared host another user can hang the program at start via a global mutex

## Problem

`Global\TandemCommanderLoadSaveRegistry_<SID>` is created with an Everyone descriptor; another user on the same RDS host can create it first and hold it, the victim's start then waits forever in the configuration read. The same pattern is used for the first-instance and legacy-configuration mutexes.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §10.

`src/dialogs4.cpp:197-219` (create), `:243` (infinite wait); `src/tasklist.cpp:381`; `src/mainwnd2.cpp:1072`; `CreateAccessableSecurityAttributes`.

## Expected

The three objects live in a private namespace bounded by the user's SID (`CreatePrivateNamespace`) or are verified to be owned by the user after opening, and the wait has a timeout with a message; a probe opens the name from another context first and the program still starts.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — moved to Next position 3
- 2026-12-13 — verified at cae5f3ca: probe at cae5f3ca: a held Global LoadSaveRegistry name hangs the start (no main window in 40 s); squatted FirstInstance skips the TEMP question; squatted LegacyCfgSession saves to 0.1
- 2026-12-13 — run started, feature 473
