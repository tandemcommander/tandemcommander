# Implementation Plan: Planning conversation, attachments, binding decisions, GitHub import

**Branch**: `429-item-planning-chat` | **Date**: 2026-11-29 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/429-item-planning-chat/spec.md`

## Summary

The conversation of 371 becomes a planning conversation: Claude (still read-only: Read, Grep,
Glob) proposes changes as `tc-proposal` blocks; the server extracts, validates and stores them;
the page shows each as a card with a diff and *Apply / Edit then apply / Dismiss*; applying runs the
backlog tool through the write queue (tray, undo, gate, frozen item, a stale check against what
Claude saw). Items get a `## Decisions` section (after *Expected*) and an `attachments/` folder
managed by new tool commands `attach` / `detach` (limits 10 MB / 25 MB / 100 files in the tool).
The implement skill reads both, passes the decisions verbatim to specify, answers clarify from
them first, stops on a decision that contradicts a rule, and never edits them. A manual planning
hold uses block / unblock. Added during planning: an *Import from GitHub* page on a new tool read
command `github-issues`, a batch import route, and the missing *Assess the issue (AI)* control.

Maintainer decisions this plan follows (spec *Clarifications*): transcript stays local; manual
hold; 10 MB / 25 MB; proposals cover sections, fields and new Inbox items; GitHub import in scope.

## Technical Context

**Language/Version**: Python 3.12+ (backlog tool, stdlib only); TypeScript 6 on Node 24.15+ (type
stripping, no build of the server); React 19, Vite 8, Tailwind 4 (web).
**Primary Dependencies**: existing pinned npm packages only (Hono, zod, TanStack Query, CodeMirror,
the existing `diff`-free UI). No new dependency: the text diff is a small LCS line diff in
`packages/shared`.
**Storage**: repository files (`backlog/items/<slug>/desc.md`, `attachments/`); the app's state
folder for conversations (`chats/<slug>.json`).
**Testing**: `python tools/backlog/test_backlog.py` (unittest), vitest (shared, server, web),
Playwright on Edge (`npm run test:e2e`), the skill dry-run probe (agents, `probe/`).
**Target Platform**: Windows 11, local only (127.0.0.1).
**Project Type**: repository tool (CLI + localhost web app).
**Performance Goals**: a 5 MB attachment listed within 3 s; a change that does not touch
attachments reads no attachment bytes; proposal extraction < 10 ms per reply.
**Constraints**: the conversation never writes; every write through `bin/backlog.sh`; body limit
256 KiB except the upload route (15 MiB); attachments served with nosniff and an image allow-list.
**Scale/Scope**: ~300 items, attachments up to 25 MB per item, conversations up to 200 turns.

## Constitution Check

- **I. Build Reproducibility**: `build.cmd` untouched; no new npm dependency; `npm ci` reproduces. PASS.
- **II. Backward Compatibility**: the product is not touched. Tool additions are additive
  (`attach`, `detach`, `github-issues`, `body` `append`, the `Decisions` heading, new JSON fields);
  conversation files of 371 load (new fields default). PASS.
- **III / IV**: Windows-safe attachment names (reserved names, forbidden characters). PASS.
- **V. Plugin Architecture**: not touched. PASS.
- **VI. UI Consistency**: the app's conventions (gate reasons on disabled controls, tray, dialogs,
  AI job panel) are reused for proposals, attachments and the import page. PASS.
- **Release documentation**: no product change, no `CHANGELOG.md` entry (as 344, 371);
  `FEATURE-HISTORY.md` entry; `PRIVACY.md` not affected (the backlog tool is not shipped; its
  GitHub reads exist since 242).

Post-design re-check: unchanged - no violation.

## Project Structure

### Documentation (this feature)

```text
specs/429-item-planning-chat/
├── spec.md  plan.md  research.md  data-model.md  quickstart.md  tasks.md
├── contracts/  backlog-cli.md  proposals.md  http-api.md  implement-skill.md
├── probe/      skill dry-run fixtures and results
└── fix-log.md  closing-report.md
```

### Source Code

```text
tools/backlog/backlog.py, test_backlog.py          Decisions, append, attach/detach, check, show/board, github-issues, fixture seam
tools/backlog-app/packages/shared/src/
  schemas/chat.ts        proposals, turn attachments
  schemas/backlog.ts     files.attachments, row counts
  api/requests.ts        attachment, proposal, GitHub batch requests
  proposals/             extract.ts (blocks -> proposals), diff.ts (line diff), names.ts (attachment name rule mirror)
tools/backlog-app/packages/server/src/
  chat/service.ts, chat/context.ts, ai/prompts/chat.md, chat/proposals.ts   extraction, outcomes, apply
  api/chat.ts            apply / dismiss routes, attachments in messages
  api/attachments.ts     upload / remove / bytes
  api/github.ts          issue list, batch import
  backlog/tray.ts        snapshot scope
  gate/rules.ts          upload body limit
  backlog/tool.ts        githubIssues, change with larger stdin
tools/backlog-app/packages/web/src/features/
  chat/                  proposal cards, composer attachments (drop, paste, picker), hold / release
  item/                  attachments list + viewer, decisions shown first, counts
  github/import-page.tsx the import page; item menu: Assess the issue (AI)
tools/backlog-app/test/fixtures, packages/server/test, e2e/   fake claude with proposals, GitHub fixture, tests
.claude/skills/tandem-backlog-implement/SKILL.md, stop-rules.md   binding decisions, attachments
.claude/skills/tandem-backlog/SKILL.md, reference.md              Decisions section, attach / detach, github-issues
```

**Structure Decision**: extend the existing tool and app in place; no new package.

## Complexity Tracking

None.
