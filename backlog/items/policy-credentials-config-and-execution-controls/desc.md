---
title: Group Policy: credentials, configuration export/import and command execution
type: feature
status: rejected
severity: 5
area: enterprise
source: manual
who: agent
created: 2026-12-13
updated: 2026-12-25
verified: -
effort: M
feature: -
related: []
depends-on: [policy-layer-foundation]
reason: merged into plugin-governance-enforcement to save runs - one run does the work of all its parts; maintainer 2026-12-25
---

# Group Policy: credentials, configuration export/import and command execution

## Problem

Administrators cannot forbid saving passwords, require a Master Password, block exporting a configuration that contains passwords, block configuration import, or disable the command line, Command Shell, User Menu editing, Email Files and Markdown remote images.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §6.2, §6.3 policies 8-12, 16-19, 25-30.

`src/pwdmngr.cpp`, `src/mainwnd3.cpp:3721,3813,3826,4218`, `src/cfgimpdlg.cpp:756`, `src/cmdshell.cpp:149`, `src/mainwnd4.cpp:818`, `src/plugins/mdview/remotefetch.cpp:38`, `src/plugins/ftp/dialogs1.cpp:1842`, `src/plugins/sftp/dialogs.cpp:880-923`.

Analysis: [Codex](../../../analysis/2026_12_13/analysis_codex_sol_6_2_high_2026_12_13.md) SEC-11

Verified at 1c165131 (2026-12-13): besides *Export Configuration*, the automatic settings backup
before every import (`src/cfgimport.cpp:1100`) writes the same content, password blobs included -
the "block exporting a configuration that contains passwords" control must cover it too.

## Expected

The listed policies exist in the catalog and the ADMX and are enforced at each site (FTP/SFTP through the header-only reader or interface 112 per the plug-in decision); every enforcement has a probe; `PRIVACY.md` updated where network behaviour changes.

## Decisions

- FTP and SFTP read their policies through the header-only reader, not through a new plug-in interface (2026-12-25)

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — depends-on restored: recorded as related by mistake at creation (feature 470)
- 2026-12-13 — extended from analysis:2026_12_13 (SEC-11)
- 2026-12-13 — moved to Next
- 2026-12-25 — maintainer decisions of 2026-12-25 recorded
- 2026-12-25 — policy-admx-adml-templates was merged into policy-update-check-and-install
- 2026-12-25 — moved to Rejected: merged into plugin-governance-enforcement to save runs - one run does the work of all its parts; maintainer 2026-12-25
