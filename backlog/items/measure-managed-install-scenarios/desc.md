---
title: Measure managed install scenarios: SYSTEM context, standard user, two RDS users
type: person-step
status: open
severity: 5
area: enterprise
source: manual
who: person
created: 2026-12-13
updated: 2026-12-25
verified: -
effort: M
feature: -
related: []
depends-on: []
reason: -
---

# Measure managed install scenarios: SYSTEM context, standard user, two RDS users

## Problem

Several enterprise claims rest on behaviour nobody measured: a silent install as SYSTEM while the program runs in a user session, a standard user on a per-machine install at the default update level, and two users on one RDS host during an update.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §14.

Inno closing protocol 080/088/118; `src/updinstall.cpp:651-673`; Restart Manager session limits.

## Expected

Each row below has a recorded result (exit code, whether the program closed and restarted, what the user saw) in the item's log, and the admin guide uses only measured statements.

## Decisions

- Windows Sandbox for the msiexec and policy rows, by scripts the agent writes and the maintainer runs; a Hyper-V VM with a test domain and an RDS role before the first enterprise release; an Intune tenant once the ADMX import is documented (2026-12-25)

## Steps

- [ ] Program running in a user session; as SYSTEM (PsExec -s or an Intune test) run the Inno setup with `/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /ALLUSERS` → record exit code, whether the program closed and whether it restarted (and in which session); repeat with `/NORESTARTAPPLICATIONS`.
- [ ] Same with a busy program (a copy running) → expected exit 5 and rollback.
- [ ] Standard user on a per-machine install, default update level, a newer release available → record what is downloaded and offered and what *Install Now* does.
- [ ] Two users on one RDS host, both running the program; an admin runs the silent update → record exit code and both sessions' state.
- [ ] Preset `Settings/Update Check` values in HKCU before the first start → the first start keeps them and the configuration is not treated as fresh in a wrong way (343).

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — depends-on restored: recorded as related by mistake at creation (feature 470)
- 2026-12-13 — moved to Person steps
- 2026-12-25 — maintainer decisions of 2026-12-25 recorded
- 2026-12-25 — dependency enterprise-decide-test-infrastructure closed: Windows Sandbox with scripts the maintainer runs; a Hyper-V VM with a domain and RDS before the first enterprise release; Intune tenant later
