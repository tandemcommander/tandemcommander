---
title: Archiver plug-ins get an extraction target of at most 259 bytes
type: bug
status: new
severity: 4
area: long-paths
source: review:524
who: agent
created: 2026-12-22
updated: 2026-12-22
verified: -
effort: M
feature: -
related: []
depends-on: []
reason: -
---

# Archiver plug-ins get an extraction target of at most 259 bytes

## Problem

Unpacking or copying out of an archive handled by a plug-in (ZIP, TAR, 7-Zip plug-in, ...) refuses a
target folder of more than 259 bytes of UTF-8 ("The path specified is too long."), for example a folder
of about 90 CJK letters that Windows takes. Feature 524 lets an external archiver take a target as long
as Windows does, and feature 097 widened the archive *name* handed to a plug-in built for interface 107
or later - but the target folder (`targetDir` of `UnpackArchive`, `UnpackOneFile`,
`UnpackWholeArchive`) was never widened by the interface, so a plug-in may still hold it in MAX_PATH
bytes. Nothing is cut (refused).

## Evidence

- `src/fileswn7.cpp` `UnpackZIPArchive` (`strlen(path) >= MAX_PATH && !PackUnpackerTakesLongTarget`)
  and `UnpackTargetLimit`, `src/dialogs3.cpp` `CUnpackDialog::TargetLimit`: MAX_PATH bytes for a plug-in
  unpacker.
- `src/plugins/shared/spl_arc.h`: `targetDir` has no documented length; the shipped ZIP plug-in copies it
  to the heap (`src/plugins/zip/extract.cpp`), the other archiver plug-ins of the tree are not audited.
- `specs/524-byte-limits-kept/fix-log.md`, *Review*, round 3 (SHOULD-2); probe row UNPACK-DLG-ZIP300
  (refused, nothing unpacked) is the control of 524.

## Expected

An archiver plug-in built for an interface version that documents long targets (a contract in
`specs/NNN-*/contracts/`, `spl_vers.h`, the shipped archiver plug-ins audited and fixed) gets a target as
long as Windows takes; an older plug-in keeps the refusal. UNPACK-DLG-ZIP300 then passes with the ZIP
plug-in.

## Log

- 2026-12-22 — created (source review:524)
- 2026-12-22 — related item plug-in-interface-for-long-paths done in feature 528
