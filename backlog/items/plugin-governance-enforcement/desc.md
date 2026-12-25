---
title: Group Policy: plug-ins, credentials, configuration and command execution
type: feature
status: open
severity: 6
area: enterprise
source: manual
who: agent
created: 2026-12-13
updated: 2026-12-25
verified: -
effort: L
feature: -
related: [policy-credentials-config-and-execution-controls]
depends-on: [policy-layer-foundation, policy-update-check-and-install]
reason: -
---

# Group Policy: plug-ins, credentials, configuration and command execution

## Problem

A plug-in loads from any absolute, UNC or `..`-escaping path stored in the user's HKCU list, so a standard user can make the signed program load any DLL at every start; administrators cannot restrict plug-ins, and an unvalidated language-module name from HKCU is loaded as an image too.

Merged from `policy-credentials-config-and-execution-controls` (Group Policy: credentials, configuration export/import and command execution):

Administrators cannot forbid saving passwords, require a Master Password, block exporting a configuration that contains passwords, block configuration import, or disable the command line, Command Shell, User Menu editing, Email Files and Markdown remote images.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §7.

`src/plugins1.cpp:2278-2299` (`InitDLL`, no `..` check at :2287-2288); `src/plugins2.cpp:1392,1412`, `:2985-2997`, `:3458-3544`; `src/dialogs5.cpp:721-809`; `src/salamdr1.cpp:4282,4363`.

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-012; [Codex](../../../analysis/2026_12_13/analysis_codex_sol_6_2_high_2026_12_13.md) SEC-19

Verified at 1c165131 (2026-12-13): `CPluginData::InitDLL` (`src/plugins1.cpp:2278-2300`) accepts
UNC, absolute and `..` paths from HKCU (or the portable `.reg`); the core's language file name
`SLGName` is read from HKCU and `lang\<SLGName>` is loaded with `SalLoadLibrary`, not as data
(`src/salamdr1.cpp:4282`, `:4338-4342`, so `..` escapes the folder); the plug-ins' `.slg` loads
(`src/plugins1.cpp:1849`, `:1876`) also run `DllMain`. A same-user write can therefore load any
DLL into the signed program - an App Control bypass, and an elevation when the program runs
elevated.

Merged from `policy-credentials-config-and-execution-controls` (Group Policy: credentials, configuration export/import and command execution):

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §6.2, §6.3 policies 8-12, 16-19, 25-30.

`src/pwdmngr.cpp`, `src/mainwnd3.cpp:3721,3813,3826,4218`, `src/cfgimpdlg.cpp:756`, `src/cmdshell.cpp:149`, `src/mainwnd4.cpp:818`, `src/plugins/mdview/remotefetch.cpp:38`, `src/plugins/ftp/dialogs1.cpp:1842`, `src/plugins/sftp/dialogs.cpp:880-923`.

Analysis: [Codex](../../../analysis/2026_12_13/analysis_codex_sol_6_2_high_2026_12_13.md) SEC-11

Verified at 1c165131 (2026-12-13): besides *Export Configuration*, the automatic settings backup
before every import (`src/cfgimport.cpp:1100`) writes the same content, password blobs included -
the "block exporting a configuration that contains passwords" control must cover it too.

## Expected

In `InitDLL`, before any load: policies install-folder-only (final path resolved), allow list and deny list by plug-in folder name, block Add/Remove in the Plugins Manager; a blocked plug-in stays in the saved list flagged and fails quietly (no repeated boxes from archive, viewer or drive entries); start-up reconciliation drops missing files and force-adds allowed ones; language-module names are validated (no separators, no `..`); probes for each.

Merged from `policy-credentials-config-and-execution-controls` (Group Policy: credentials, configuration export/import and command execution):

The listed policies exist in the catalog and the ADMX and are enforced at each site (FTP/SFTP through the header-only reader or interface 112 per the plug-in decision); every enforcement has a probe; `PRIVACY.md` updated where network behaviour changes.

## Decisions

- Restrictions come from policy only, the defaults without a policy do not change: install-folder-only, allow and deny lists by plug-in folder name, block Add (2026-12-25)
- No change of the plug-in interface: a plug-in that needs a policy includes the header-only reader (2026-12-25)
- No signature check in the program: that is left to App Control (WDAC), with a sample policy in the administrator guide (2026-12-25)
- An allow list that cannot be read denies (2026-12-25)
- FTP and SFTP read their policies through the header-only reader, not through a new plug-in interface (2026-12-25)

## Approach

Order of the parts: the plug-in restrictions, then credentials, configuration export and import, then command execution. Every policy is an entry of the catalog and shows its control as managed.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — depends-on restored: recorded as related by mistake at creation (feature 470)
- 2026-12-13 — extended from analysis:2026_12_13 (TC-SEC-012, SEC-19)
- 2026-12-13 — moved to Next
- 2026-12-25 — maintainer decisions of 2026-12-25 recorded
- 2026-12-25 — dependency enterprise-decide-plugin-governance-defaults closed: policy only, defaults unchanged; header-only reader for plug-ins, no interface change; signature checks left to App Control
- 2026-12-25 — Problem extended by the merge of policy-credentials-config-and-execution-controls
- 2026-12-25 — Evidence extended by the merge of policy-credentials-config-and-execution-controls
- 2026-12-25 — Expected extended by the merge of policy-credentials-config-and-execution-controls
- 2026-12-25 — Decisions extended by the merge of policy-credentials-config-and-execution-controls
- 2026-12-25 — Approach extended by the merge of policy-credentials-config-and-execution-controls
- 2026-12-25 — merged with policy-credentials-config-and-execution-controls to save runs; maintainer 2026-12-25
