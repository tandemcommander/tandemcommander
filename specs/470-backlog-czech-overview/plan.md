# Implementation Plan: A plain-language overview of backlog items on demand

**Branch**: `470-backlog-czech-overview` | **Date**: 2026-12-13 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/470-backlog-czech-overview/spec.md`

## Summary

Two independent additions to the project's planning tooling, neither touching the product:

1. **`overview` operation of the `/tandem-backlog` skill** (US1-US3): a read-only operation that
   resolves one item, several items, a section or a `list` filter with the existing read
   commands (`BL show --json`, `BL list --json`), and answers with a plain-language summary
   (one item) or a table (several), in Czech by default, optionally written into one Markdown
   file outside `backlog/`. It is pure skill instructions: no tool code, no stored data.
2. **Navigation line in `BACKLOG.md`** (US4): `bin/backlog.sh` writes one derived line
   `Go to: [In progress](#in-progress) (n) · … · [Legend](#legend)` before the first section on
   every rewrite of `BACKLOG.md` (like the derived table cells), and `check` reports a missing,
   duplicated, misplaced or stale line as the new rule `navigation`, which `sync` repairs.

## Technical Context

**Language/Version**: Markdown skill instructions (Claude Code skill); Python 3.12+ (the backlog
tool `tools/backlog/backlog.py`, stdlib only)  
**Primary Dependencies**: none new  
**Storage**: files - `backlog/BACKLOG.md` (one new derived line); items unchanged  
**Testing**: `python -m unittest tools/backlog/test_backlog.py` (204 tests, seeded-defect case
per check rule); the backlog app's `npm test` in `tools/backlog-app` (vitest; uses the same
fixture `tools/backlog/fixtures/valid`) - must stay green  
**Target Platform**: the maintainer's Windows workstation (Git Bash), GitHub rendering of
`BACKLOG.md`  
**Project Type**: developer tooling (CLI tool + agent skill)  
**Performance Goals**: none beyond today's (the line is computed from rows already parsed)  
**Constraints**: the autonomous loop refuses to start a run while `check` reports any finding
(`tools/backlog/loop.py`), so the real `BACKLOG.md` gets the line in the same change that adds
the rule; `sync` refuses on `ov.errors`, so the navigation finding must not be an `ov.errors`
entry (it would block its own repair)  
**Scale/Scope**: 389 items, 8 sections; one skill file + its reference, one tool, one fixture,
two contracts of feature 242

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

| Principle | Assessment |
|---|---|
| I. Build Reproducibility | Not affected: no product source, build script or dependency changes. |
| II. Backward Compatibility | The product is untouched. In the tool: every command, option, exit code and JSON output stays; `BACKLOG.md` gains one derived line, which older readers ignore (the parser only looks at `## ` headings, `Last triaged:` and tables). The backlog app reads the board through `board --json`, which is unchanged. |
| III. Incremental Modernization | Small additive change of existing tooling. |
| IV. Windows Platform Commitment | Not affected. |
| V. Plugin Architecture Preservation | Not affected. |
| VI. UI Consistency | Not affected (no program UI). |

**Gate: PASS** (no violations; Complexity Tracking empty).

Project rules that apply (CLAUDE.md): backlog files stay English (the overview is not stored);
the backlog changes only through `bin/backlog.sh`; scripts are written with editor tools; every
`bin/` script keeps `--help` (none added); an independent refute-first review of the finished
change; findings of severity ≥ 6 go to the *Inbox*.

## Project Structure

### Documentation (this feature)

```text
specs/470-backlog-czech-overview/
├── spec.md
├── plan.md               # this file
├── research.md           # Phase 0
├── data-model.md         # Phase 1
├── quickstart.md         # Phase 1
├── contracts/
│   ├── overview-operation.md   # the skill operation (input, output, rules)
│   └── navigation-line.md      # the BACKLOG.md line, its derivation and check rule
├── checklists/requirements.md
├── fix-log.md            # during implementation
└── tasks.md              # /speckit-tasks
```

### Source Code (repository root)

```text
.claude/skills/tandem-backlog/
├── SKILL.md              # §1 operation table, §0.2/§0.3 read-only lists, new §2.17 overview
└── reference.md          # new §7 Plain-language overview: writing rules, glossary of values

tools/backlog/
├── backlog.py            # navigation line: render (save_overview), check rule 'navigation'
├── test_backlog.py       # tests: render, counts follow move/new/remove, seeded defect, sync repairs
└── fixtures/valid/backlog/BACKLOG.md   # fixture gains the line (shared with the backlog app tests)

backlog/BACKLOG.md        # gains the line (written by 'bin/backlog.sh sync')
specs/242-backlog-system/contracts/overview-format.md   # documents the line
specs/242-backlog-system/contracts/cli.md               # 'navigation' in the check rules (if listed there)
specs/FEATURE-HISTORY.md  # entry 470
```

**Structure Decision**: no new files outside the feature folder; the operation lives in the
existing skill and the line in the existing tool, next to the code that already derives the
table cells (`render_overview`) and checks them (`check`, rule `derived`).

## Complexity Tracking

No violations.
