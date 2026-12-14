---
title: TAR: a hard link to a name that clashes after cleaning copies the other member
type: bug
status: open
severity: 1
area: archives
source: review:478
who: agent
created: 2026-12-14
updated: 2026-12-14
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# TAR: a hard link to a name that clashes after cleaning copies the other member

## Problem

Since feature 478 the TAR plug-in cleans every component of tar member names and link names
(`:` and other invalid characters become `_`, trailing dots and spaces become `_`, a device name gets
a `_` prefix). Two different stored names can then become the same name: `a:b` and `a_b` both become
`a_b`. A hard link resolves to the latest earlier member of the name it refers to. So in a tar holding
`a:b` (data X), then `a_b` (data Y), then a hard link `c -> a:b`, the link is extracted with Y instead
of X. This only arises from a crafted archive, and it writes inside the target folder only.

## Evidence

Review 2 of feature 478, NOTE-B (`specs/478-gz-stored-name-escape/fix-log.md`, *Review*), by reading
at ae577a9c: `src/plugins/tar/untar.cpp` `ReadArchiveHeader` cleans `header.Name` and the normalized
`header.LinkName` (`CleanNormalizedName`); the link resolver (`CSalTarLinkResolver`,
`src/common/saltarlink.h`, the latest earlier definition of the name, features 309 and 325). Not
measured: no such fixture was built.

## Expected

A hard link names the member whose stored name it gives. For example, resolve on the raw normalized
name and use the cleaned one only for the file it writes. Or report such a link as ambiguous, the way
309 reports a link with `..`.

## Notes

Severity 1: it needs a crafted archive with two names that clash after cleaning plus a link to the
first. The extracted data stays inside the target, and the user is already asked whether to overwrite
when the two members themselves clash (spec of 478, Clarifications).

## Log

- 2026-12-14 — created (source review:478)
- 2026-12-14 — moved to Next
