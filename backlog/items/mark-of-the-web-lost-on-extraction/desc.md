---
title: Files extracted from archives lose the Mark of the Web
type: improvement
status: in-progress
severity: 6
area: enterprise
source: manual
who: agent
created: 2026-12-13
updated: 2026-12-26
verified: 2026-12-26 731b3b2a9
effort: M
feature: 554
related: []
depends-on: []
reason: -
---

# Files extracted from archives lose the Mark of the Web

## Problem

Files unpacked from a downloaded ZIP, 7z, TAR, CAB or ISO - also files opened from inside an archive through the disk cache - carry no `Zone.Identifier`. Office then skips Protected View and the "block macros from the internet" policy, and SmartScreen's reputation check is skipped. Explorer, 7-Zip (22.00+) and WinRAR propagate the mark; security baselines check for it.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §9 item 3.

`Zone.Identifier` appears only in the stream-ignore list `src/fileswn6.cpp:1898` and a comment in `src/plugins/zip/add.cpp:1112`; no `IAttachmentExecute` / `IZoneIdentifier`; the 7-Zip plug-in does not use 7-Zip's zone mode. Plain copy keeps streams (`src/worker.cpp:2370`).

## Expected

When the archive has a `Zone.Identifier`, every file extracted or opened from it gets the same zone (ZoneId plus ReferrerUrl/HostUrl), in the core's unpack path and in every unpacker plug-in; the Attachment Manager's "do not preserve zone information" setting is honoured; a probe extracts from a marked ZIP, 7z and TAR and reads the streams back.

## Decisions

- The mark is propagated always, also without any policy - it is a security fix in itself; a policy to tune it may come later with the policy items (2026-12-25)

## Notes

The default (always on vs. by policy) is part of the policy-semantics decision; a policy to tune it belongs to the policy items. FTP/SFTP downloads and Git checkouts are out of scope here.

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-014 (rated High there) - confirmed at 1c165131: `Zone.Identifier` appears only
in `src/fileswn6.cpp:1898` (a stream-ignore list) and a comment in `zip/add.cpp:1112`; no
`IZoneIdentifier` or `IAttachmentExecute`. The analysis also asks for FTP / SFTP downloads to be
marked; this item keeps them out of scope - a separate item would be the maintainer's choice.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — depends-on restored: recorded as related by mistake at creation (feature 470)
- 2026-12-13 — extended from analysis:2026_12_13 (TC-SEC-014)
- 2026-12-13 — moved to Next
- 2026-12-25 — maintainer decisions of 2026-12-25 recorded
- 2026-12-25 — dependency enterprise-decide-policy-root-and-semantics closed: SOFTWARE\Policies\Tandem Commander in HKLM and HKCU, HKLM wins; Recommended subkey; malformed values ignored and shown, unreadable allow lists deny; read at start with a restart note; the portable edition honours policies; the Mark of the Web is propagated always, without a policy
- 2026-12-26 — verified at 731b3b2a9: measured at 731b3b2a9: hidden-desktop probe, marked zip, 7z, tar, tgz, gz, cab, iso and external 7-Zip unpacked by Alt+F9 and F5 - 0 files carry the mark
- 2026-12-26 — run started, feature 554
