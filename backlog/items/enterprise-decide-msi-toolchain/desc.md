---
title: Enterprise: choose the MSI toolchain and how it is vendored
type: decision
status: open
severity: 5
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

# Enterprise: choose the MSI toolchain and how it is vendored

## Problem

Building an MSI needs a toolchain. The recommended WiX v7 ships its binaries under the Open Source Maintenance Fee EULA and arrives as NuGet packages, which conflicts with the project's zero-NuGet / vendored-dependencies rule and constitution I (build reproducibility). Every MSI item waits on this choice.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §4.1.

Inno Setup is an installed prerequisite today (`setup/build_setup.cmd:38-51`), not vendored. WiX OSMF FAQ: https://docs.firegiant.com/wix/osmf/faq/

## Expected

A recorded decision: the WiX version, how it is obtained at build time without a network fetch, where it lives in the tree, and the constitution I clarification text.

## Question

Which MSI toolchain, and how is it brought into the build?

## Options

- **A - WiX v7, vendored nupkg + local feed.** `tools/wix/packages/` with SHA-256 per package and a `nuget.config` holding `<clear/>`; the maintainer accepts the OSMF EULA v1.1 (`-acceptEula wix7`); the fee is owed only by revenue-generating organisations above US$10,000/year, which the FAQ does not address for non-revenue projects. Maintained, VS2022 MSBuild suffices.
- **B - WiX v7, the extracted `wix.exe` committed** and called from `setup/build_msi.cmd`; no NuGet at all; same EULA.
- **C - WiX v5.** MS-RL only, no OSMF, but unmaintained since 2024.
- **D - no MSI** (keep Inno only, document it for Intune/SCCM).

## Recommendation

A or B (B is the simplest offline build), with a constitution I amendment saying installer toolchains are pinned prerequisites outside the C++ vendoring rule. C only if the EULA is refused.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — moved to Decisions for the maintainer
