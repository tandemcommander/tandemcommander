---
title: The crash message invites a public issue without saying the report holds paths
type: improvement
status: open
severity: 2
area: privacy-security
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: S
feature: -
related: [bug-report-module-line-install-path]
depends-on: []
reason: -
---

# The crash message invites a public issue without saying the report holds paths

## Problem

After a crash the message box asks the user to attach the report to a public GitHub issue, but does
not say that the report holds folder and file names, the full command line, drive serial numbers
and raw memory excerpts that can contain fragments of passwords or other text. `PRIVACY.md` asks the
user to read the report first; the dialog the user actually sees does not.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-039

Verified at 1c165131 by reading: `src/callstk.cpp:870-892` `ShowBugReportMessage` and
`src/lang/texts.rc2:1868` `IDS_BUGREPORT_SAVED`; content `src/bugreprt.cpp:737-868` (28-byte
excerpts per register and stack slot), `:1413ff` (panels), `:1723` (command line), `:2429-2475`
(drives); `PRIVACY.md:256-269`. The analysis's "remotely triggered through the task list" is false:
the task list is session-local.

## Expected

The message (and the fallback text in `callstk.cpp`, kept identical) asks the user to read the
report and remove anything private before attaching it; whether the memory excerpts stay on by
default is left to the maintainer.

## Notes

Reports are per user, written CREATE_NEW and never sent, and `PRIVACY.md` discloses everything, so
this is only a wording gap. A string change needs the `.slt` refresh (stop-rules §2.13).

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
