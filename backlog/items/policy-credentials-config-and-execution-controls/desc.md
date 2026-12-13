---
title: Group Policy: credentials, configuration export/import and command execution
type: feature
status: new
severity: 5
area: enterprise
source: manual
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: M
feature: -
related: []
depends-on: [policy-layer-foundation, policy-admx-adml-templates]
reason: -
---

# Group Policy: credentials, configuration export/import and command execution

## Problem

Administrators cannot forbid saving passwords, require a Master Password, block exporting a configuration that contains passwords, block configuration import, or disable the command line, Command Shell, User Menu editing, Email Files and Markdown remote images.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §6.2, §6.3 policies 8-12, 16-19, 25-30.

`src/pwdmngr.cpp`, `src/mainwnd3.cpp:3721,3813,3826,4218`, `src/cfgimpdlg.cpp:756`, `src/cmdshell.cpp:149`, `src/mainwnd4.cpp:818`, `src/plugins/mdview/remotefetch.cpp:38`, `src/plugins/ftp/dialogs1.cpp:1842`, `src/plugins/sftp/dialogs.cpp:880-923`.

## Expected

The listed policies exist in the catalog and the ADMX and are enforced at each site (FTP/SFTP through the header-only reader or interface 112 per the plug-in decision); every enforcement has a probe; `PRIVACY.md` updated where network behaviour changes.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — depends-on restored: recorded as related by mistake at creation (feature 470)
