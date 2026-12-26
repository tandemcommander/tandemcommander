---
title: Update the 7-Zip engine from 26.03 to 26.06 (three releases fix vulnerabilities)
type: tech-debt
status: in-progress
severity: 6
area: archives
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-26
verified: 2026-12-26 4002c86ba
effort: M
feature: 553
related: [dll-search-order-hardening]
depends-on: []
reason: -
---

# Update the 7-Zip engine from 26.03 to 26.06 (three releases fix vulnerabilities)

## Problem

`7za.dll` is built from 7-Zip 26.03 (2026-09-03). Upstream 26.04, 26.05 and 26.06 each record "Some
bugs and vulnerabilities were fixed" without naming formats. `7za.dll` opens untrusted 7z, RAR and
RAR5 archives in the program's process in the default configuration, so any fix in the compiled
subset is a live exposure. `architecture/13-enterprise-readiness.md` §9 still calls 26.03 current.

## Evidence

Analysis: [Codex](../../../analysis/2026_12_13/analysis_codex_sol_6_2_high_2026_12_13.md) SEC-18 (the 7-Zip row; it also corrects [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) section 8.1, which calls 7-Zip current)

Verified at 1c165131: `src/plugins/7zip/7za/C/7zVersion.h:4,13` (26.03); `7za/TC-PATCHES.md` (the
compiled subset and one patch in `C/Threads.c`; upgrade procedure
`specs/087-7zip-2603-rar/contracts/engine-build.md` E1); 7-zip.org `history.txt` fetched 2026-12-13.
The only CVE in the 26.03 entry (CVE-2026-58052, Mark of the Web) does not apply - Tandem Commander
never propagates the mark.

## Expected

The subset is replaced by 26.06 (the SHA-256 of the source archive recorded in `TC-PATCHES.md`) and
the `Threads.c` patch re-applied; the 087 probes (7z read and write, RAR / RAR5, password, link
skipping) pass; `doc/third_party.txt` and `architecture/13` §9 name the version.

## Notes

Severity 6 because the scope is unknown (unsure -> lower). Diffing 26.03 to 26.06 over `C/` and
`CPP/7zip/{Archive/7z, Archive/Rar, Compress, Crypto}` would settle it, and would raise it to 8 if
a decoder fix appears there.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
- 2026-12-22 — related item update-vendored-zlib-sqlite-libssh2 done in feature 532
- 2026-12-25 — sbom-and-vendored-cve-check-per-release was merged into dll-search-order-hardening
- 2026-12-26 — verified at 4002c86ba: still 26.03 at 4002c86ba (file version of 7za.dll, 7zVersion.h); 26.04-26.06 change decoders of the compiled subset
- 2026-12-26 — run started, feature 553
