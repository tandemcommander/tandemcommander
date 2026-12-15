---
title: ISO plug-in: no probe unpacks a well-formed DAO data NRG image with delete
type: tech-debt
status: new
severity: 2
area: archives
source: review:501
who: agent
created: 2026-12-15
updated: 2026-12-15
verified: -
effort: S
feature: -
related: [iso-plug-in-an-nrg-daox-chunk-applies-track-entries-read]
depends-on: []
reason: -
---

# ISO plug-in: no probe unpacks a well-formed DAO data NRG image with delete

## Problem

Feature 501 made `readCUEX` (as `readETNF` / `readETN2`) mark an NRG image's listing incomplete when a
CUEX chunk is skipped by its bounds or cut by a short read - a whole unpack then fails and "Delete archive
after unpacking" keeps the image. That a **well-formed** disc-at-once (DAO) data image (CUEX + DAOX chunks,
Mode 1 tracks) is not marked, so a whole unpack with delete still deletes it, is shown only by reading the
code: no probe unpacks such an image. The CUEX probes (350) use audio tracks, which cannot be extracted.

## Evidence

- Review 2 of feature 501, NOTE 1 (`specs/501-nrg-etnf-bounds/fix-log.md`, section *Review*): the new
  marks in `src/plugins/uniso/nrg.cpp` `readCUEX` (at the commit closing 501) are proven by the probe
  only negatively (row D-CUEX of `specs/501-nrg-etnf-bounds/probe/nrg501_probe.ps1`: an oversized CUEX
  chunk keeps the image); the positive control D-FIT is an ETNF image.
- `specs/350-nrg-cuex-bounds/probe/img350.py` builds only audio CUEX images; the regression rows of 501
  (`regress_350.txt`) open and copy them, they never unpack.

## Expected

A probe row unpacks a well-formed DAO data NRG image (one or two Mode 1 tracks of an ISO 9660 seed in
CUEX + DAOX chunks, as Nero lays them out) with "Delete archive after unpacking": the files are
extracted and the image is deleted (the listing is not marked incomplete).

## Notes

- Code reading in review 2: a well-formed chunk never reaches the marks (the bounds fit every real disc;
  a short read inside a chunk that fits the file cannot happen with `CBufferedFile::Read`). The row is a
  regression guard, not a known defect.
- The DAOX entry layout the reader takes (`readDAOX`) is in `nrg.cpp`; the related item about DAOX
  entries read past their chunk may change it.

## Log

- 2026-12-15 — created (source review:501)
