---
title: Recycle Bin as deep as File Explorer: ship a helper that is not long-path aware?
type: decision
status: new
severity: 4
area: file-ops
source: leftover:518
who: person
created: 2026-12-21
updated: 2026-12-21
verified: -
effort: M
feature: -
related: []
depends-on: []
reason: -
---

# Recycle Bin as deep as File Explorer: ship a helper that is not long-path aware?

## Problem

Tandem Commander declares `longPathAware`, and for such a program Windows' Recycle Bin takes paths
of about 259 characters only (up to ~290 after a first recycle in the process). File Explorer is not
long-path aware and the same system code recycles paths of up to 2,000 characters for it (the
Recycle Bin then stores the `\\?\` form). Since feature 518 the program never lets Windows delete such
an item permanently by surprise - it sets it aside and asks "delete permanently?" - but it still
cannot put into the Recycle Bin what File Explorer can.

## Evidence

Feature 518 (`specs/518-path-length-recycle-bin/fix-log.md`, *Shell measurement*): a 300 / 1,000 /
2,000-unit file recycled by a plain process (`probe/rbmeasure.cpp`, `rbm_plain.exe`), deleted
permanently by the same code in a long-path-aware one (`rbm_lpa.exe`, manifest `probe/lpa.manifest`);
5,000 units fail in both. Handing the shell the `\\?\` form fails (E_UNEXPECTED). Explorer's manifest
has no `longPathAware`. The program's manifest: `src/manifest.xml` (longPathAware true).

## Expected

The maintainer decides whether the program gets a way to recycle items deeper than its own limit,
and the item is either rejected or becomes an implementation item.

## Question

Should Tandem Commander ship a small helper program without `longPathAware` (or another host for
the same call) that performs the Recycle Bin delete of the items the program itself cannot recycle?

## Options

- **A** Ship a helper (e.g. `tcrecycle.exe` next to the program, signed, in the installer and the
  portable ZIP): items set aside by `CShellDelete` are offered to it first; only what it cannot take
  is asked about. Consequences: a new shipped binary (installer, signing, `PRIVACY.md` unaffected),
  one more process start per delete that has such items; recycles up to ~2,000 characters.
- **B** Keep 518's behaviour: the program asks "delete permanently?" for such items (the user can
  still use File Explorer to recycle them). No new binary.

## Recommendation

A - the item behind 518 decided "as good as Windows or better" (its decision 2, with this part left to the maintainer because it ships a new binary); B is the choice if no new binary should ship: 518 already keeps such items safe and asks before deleting them permanently.

## Log

- 2026-12-21 — created (source leftover:518)
