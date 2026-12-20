---
title: Plug-ins can work with paths longer than 259 bytes
type: feature
status: open
severity: 4
area: plugin-api
source: manual
who: agent
created: 2026-12-20
updated: 2026-12-20
verified: -
effort: L
feature: -
related: [259-byte-limits-kept, relative-path-under-a-deep-plug-in-file-system-path-is, ftp-local-long-paths, plugin-ansi-services-interface-decision]
depends-on: [one-path-length-rule-and-the-recycle-bin-limit]
reason: -
---

# Plug-ins can work with paths longer than 259 bytes

## Problem

Paths of plug-in file systems (FTP, SFTP, Registry Editor, portable devices) and folder paths inside
archives are limited to 259 bytes by the plug-in interface. A longer archive member is left out of the
listing with a message; a deep remote folder cannot be opened.

## Evidence

At f48b4167: `src/fileswn3.cpp`, around line 2095 (user part of a plug-in path), `src/fileswn8.cpp:763` and
`:1001` (copy into an archive or plug-in path), `src/common/sallistingname.h` (folder part of an archive
listing at most 255 bytes), `src/plugins/sftp/fs.cpp:672, 756`. Interface: `src/plugins/shared/spl_fs.h`,
version 111. The archive limit was confirmed by a Sandbox test of 0.6.1.

## Expected

- A plug-in that declares support gets and returns long paths through functions added to the interface.
- Older plug-ins keep loading and working with the present limit.
- SFTP, FTP and the archive plug-ins use it; a path over the new limit is still refused, never cut.
- The contract is in `specs/NNN-*/contracts/` and the version in `spl_vers.h`.

## Decisions

- Extend the plug-in interface for long paths by adding functions; existing ones do not change and older plug-ins keep loading (2026-12-20)
- Path and name lengths follow Windows: count UTF-16 units as Windows does, never UTF-8 bytes, and apply the limit Windows has at that place. Compatibility with Windows has priority over every other reason to keep a limit (2026-12-20)
- Support Windows as fully as possible, or better: where the system allows more than its own tools such as Explorer do, the program uses it (2026-12-20)

## Approach

Write the contract first and review it independently. Archive listings and file systems may become two
runs; then the first one delivers the contract and one plug-in as proof.

## Notes

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

2026-12-20: the maintainer decided the question of the code-page services (option B, `plugin-ansi-services-interface-decision`). That item comes first and sets the rules for new services (encoding, buffer sizes); follow its contract here.

## Log

- 2026-12-20 — created (source manual)
- 2026-12-20 — edited Decisions
- 2026-12-20 — relations added
- 2026-12-20 — moved to Next
- 2026-12-20 — order against the code-page services recorded
- 2026-12-20 — the limits of 097 and 101 are open again; rule of Windows lengths added
- 2026-12-20 — maintainer decision 2026-12-20 recorded: as good as Windows or better
