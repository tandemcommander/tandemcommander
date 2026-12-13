---
title: Backlog app launcher opens an unchecked address from a stale instance's port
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

# Backlog app launcher opens an unchecked address from a stale instance's port

## Problem

A second start reads `instance.json`, posts to its port and passes whatever `url` comes back to
`rundll32 url.dll,FileProtocolHandler` (ShellExecute). It never checks that the named process is
alive, which `contracts/launcher.md` step 1 requires. After a crash leaves the file behind, another
local user listening on 127.0.0.1:47321 can make the maintainer's session open file:, UNC or program
targets. Two smaller gate gaps: the chat stream path is missing from `STREAM_PATH` (no Origin /
Sec-Fetch-Site check; `contracts/security.md` rule 3 says every stream), and protocol-relative
`//host` links count as internal.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-027, TC-SEC-059

Read at 1c165131: `tools/backlog-app/packages/server/src/main.ts:65-73` (`openBrowser`), `:83-120`
(`askInstance`, `:106`), `:146-155` (`main`, before `restrictToOwner` at `:165`);
`gate/rules.ts:33`; `api/chat.ts:80`; `web/src/components/markdown.tsx:67`. Not a defect: the
`bootCodes` map (minting needs the token or the launcher secret; expired codes are dropped).

## Expected

The launcher asks only a live process with the matching creation time, and opens only
`http://127.0.0.1:<instance port>/?boot=<code>`, otherwise it prints and refuses; `STREAM_PATH`
covers the chat stream, with a gate test; links starting with `//` are external.

## Notes

Severity 3: a developer tool, another user on a shared host plus a crash; threat (b) of the 344 security contract makes it in scope.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
