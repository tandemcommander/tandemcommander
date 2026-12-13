---
title: Release provenance: pinned CI actions, published hashes, build attestations
type: tech-debt
status: new
severity: 3
area: enterprise
source: manual
who: both
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: M
feature: -
related: []
depends-on: []
reason: -
---

# Release provenance: pinned CI actions, published hashes, build attestations

## Problem

Releases are built and signed on the maintainer's workstation without attestations, SHA-256 hashes are not published in the release steps, and one CI action is pinned to `@master`.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §9 item 9.

`.github/workflows/pr-msbuild.yml:51` (`ammaraskar/msvc-problem-matcher@master`); `tools/codesign/codesign.cfg:12`; no `/Brepro`.

## Expected

CI actions pinned by commit SHA; SHA-256 of every release asset published in the release notes; optionally `/Brepro` and a recorded toolchain; later a CI-built release with GitHub build attestations (needs cloud signing - the person's part).

## Log

- 2026-12-13 — created (source manual)
