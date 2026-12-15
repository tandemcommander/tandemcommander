---
title: Session IPC objects trust any writer: process list and copy-hook memory
type: bug
status: in-progress
severity: 5
area: privacy-security
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-15
verified: 2026-12-15 ab6b8830
effort: M
feature: 495
related: [shell-extension-runtime-self-registration, copy-hook-for-drag-out-of-archives]
depends-on: []
reason: -
---

# Session IPC objects trust any writer: process list and copy-hook memory

## Problem

The process list (mapping, mutex, two events) and the copy-hook mutex, map and paste event are
session objects with an Everyone GENERIC_ALL descriptor and no label, so any Medium-IL process of
the session - also against an elevated instance, or another user's instance started with runas -
can make an instance crash (BREAK), end itself (TERMINATE), change its panel paths, title and icon
(ACTIVATE), freeze its main thread (the paste event) or hang its start (holding the copy-hook mutex,
INFINITE waits). The item count is never bounded: every new start crashes when it exceeds 500, and
`GetItems` copies up to about 4.7 KB of attacker bytes past a 500-entry stack array (Tasks dialog,
settings import). The mapped size is never checked (a squatted small section crashes `Init`).

## Evidence

Analysis: [Codex](../../../analysis/2026_12_13/analysis_codex_sol_6_2_high_2026_12_13.md) SEC-04, SEC-13; [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-011, TC-SEC-035

Verified at 1c165131 by reading:
- `src/tasklist.cpp:277` `CTaskList::Init` (Everyone GENERIC_ALL via
  `CreateAccessableSecurityAttributes`); `:89-205` `FControlThread` (only TodoUID, PID and a
  timestamp, read from the same writable map); `:215` (INFINITE wait); `:312`, `:347`, `:429`,
  `:485`, `:532` (`memcpy` into the caller's array), `:573`, `:631`, `:711`.
- Callers with 500-entry stack arrays: `src/dialogs5.cpp:3844`, `src/cfgimport.cpp:428`.
- `src/salshlib.cpp:55-64` `InitSalShLib` (INFINITE at start-up); `src/mainwnd3.cpp:6766-6806` (a 5 s
  poll per forged message).
- `src/salamdr6.cpp:2299` `CreateAccessableSecurityAttributes`; `GetLengthSid(PSID*)` at `:2315` is
  a real type error but harmless (the ACL is always at least the 48 bytes needed).
- Feature 473's fix-log says these objects were left out of its scope.
- Not reachable: redirecting the paste target (`shellsup.cpp:1469-1486`, `salshlib.cpp:617`) needs
  the shell extension, which is not shipped.

## Expected

Descriptor = the user's SID + SYSTEM with an explicit mandatory label at the creator's integrity
level, names scoped by user and integrity level (or the 473 user namespace plus a level suffix).
Every reader works on a local copy with the count clamped to the 500 maximum and strings forced to
NUL; the view size is checked before use; copy-hook waits are bounded; the copy-hook objects and
the paste listener exist only when the shell extension is registered. Probes: a hostile writer at
Medium IL against an elevated copy, a count of 0xFFFFFFFF, a pre-created small section, a held
copy-hook mutex.

## Notes

Severity 5: a local attacker in the same session; the cross-IL case is UAC, which Microsoft does
not treat as a boundary. The /GS cookie most likely turns the stack overflow into a crash. Measure
first whether a Medium-IL process can open for writing the objects an elevated copy created
(expected: yes) and whether a Low-IL one is refused (expected: yes). salbreak and older copies share
the layout (`tasklist.cpp:28`); a name change splits them from 0.x copies - acceptable, but record
it.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
- 2026-12-15 — verified at ab6b8830: reproduced at ab6b8830 by a hidden-desktop probe: Everyone GA descriptors, count 0xFFFFFFFF and 600 crash, 4 KB section crash, held copy-hook mutex hangs the start, forged paste freezes, Low-labelled squat obeyed
- 2026-12-15 — run started, feature 495
