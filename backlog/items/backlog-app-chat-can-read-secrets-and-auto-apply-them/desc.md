---
title: Backlog app chat can read secrets in the tree and Auto-apply them into an item
type: bug
status: open
severity: 3
area: tooling
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Backlog app chat can read secrets in the tree and Auto-apply them into an item

## Problem

The item chat runs claude with Read, Grep and Glob in the repository root and gives it the item's
files, including a verbatim GitHub `issue.md`. Nothing denies reading `temp/**` (where the DeepL
key lives) or other ignored secret files. With *Auto-apply* (437) a proposal carrying such text is
written into `desc.md` without a review card, and from there into a commit that is public once
pushed.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-048 (part 1)

Read at 1c165131: `tools/backlog-app/packages/server/src/chat/service.ts:95`, `:165-181` (chat
arguments), `:791` (working folder); `specs/344-backlog-web-app/research.md:358` (the rationale
covers only writing and running, not reading secrets).

## Expected

Deny rules for `temp/**`, `.env*`, `*.pfx`, `*.key` and `.claude/settings.local.json` in the chat and
AI jobs; *Auto-apply* not offered, or off, for items whose source is `github#N`; a test checks the
arguments. *Auto-apply* stays the maintainer's switch (437).

## Notes

Severity 3: needs an imported malicious issue, Auto-apply on and a push. Whether Read outside the working folder is denied in this mode needs measuring.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
