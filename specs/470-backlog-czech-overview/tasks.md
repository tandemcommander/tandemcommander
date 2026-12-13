# Tasks: A plain-language overview of backlog items on demand

**Input**: Design documents from `specs/470-backlog-czech-overview/`
**Prerequisites**: plan.md, spec.md, research.md, data-model.md, contracts/, quickstart.md

**Tests**: the tool part (US4) gets unit tests - the tool's suite has a seeded-defect case per
check rule (SC-004 of feature 242), so a new rule needs one. The skill part (US1-US3) is
validated by the quickstart scenarios B1-B8.

## Format: `[ID] [P?] [Story] Description`

## Phase 1: Setup

- [X] T001 Create the running fix log `specs/470-backlog-czech-overview/fix-log.md` (baseline: `bin/backlog.sh check` result, `python -m unittest tools/backlog/test_backlog.py` result, loop and lock status)

## Phase 2: Foundational

- [X] T002 Confirm the backlog is idle before any change of `backlog/`: `bin/backlog.sh lock status` → `free`, `bin/backlog-loop.sh status` → not running or paused, no live app edit lock; record in `specs/470-backlog-czech-overview/fix-log.md`

**Checkpoint**: baseline recorded; user stories can start.

## Phase 3: User Story 1 - Understand one item in plain words (P1) 🎯 MVP

**Goal**: `/tandem-backlog overview <item>` answers with a plain-language summary and facts.
**Independent Test**: quickstart B1-B4, B8; `git status` unchanged.

- [X] T003 [US1] Add the plain-language writing rules as `## §7 Plain-language overview` (content rules, words for severity bands / effort / who / statuses, one-item and table layouts, Czech and English labels) to `.claude/skills/tandem-backlog/reference.md`, per `contracts/overview-operation.md`
- [X] T004 [US1] Add the operation `overview` to `.claude/skills/tandem-backlog/SKILL.md`: a row in the §1 operation table (words incl. Czech synonyms), `overview` among the read-only operations in §0.2 and §0.3 (agent mode) and §0.5, and a new section `### 2.17 overview <item | items | section | filter> (changes nothing)` describing resolution, reading (`show --json`, `list --needs`, `legend`) and the one-item report
- [X] T005 [US1] Update the skill's front matter `description` and `argument-hint` in `.claude/skills/tandem-backlog/SKILL.md` so the operation is discoverable

## Phase 4: User Story 2 - Skim a whole section or a filtered set (P1)

**Goal**: sections and filters give a table of every requested item; optional output file.
**Independent Test**: quickstart B5, B6.

- [X] T006 [US2] Extend §2.17 in `.claude/skills/tandem-backlog/SKILL.md` with several items / section / filter (membership and order from `BL list … --json`, no limit, count line) and the output-file rules (named path or a new file in the session's temporary folder, never under `backlog/`, no silent overwrite, report the full path)

## Phase 5: User Story 3 - Language (P2)

**Goal**: Czech by default, another language only when asked.
**Independent Test**: quickstart B1 vs B7.

- [X] T007 [US3] State the language rule of the operation in §2.17 and in the User Input note at the top of `.claude/skills/tandem-backlog/SKILL.md` (the overview is the one answer that defaults to Czech; nothing is written into `backlog/`)

## Phase 6: User Story 4 - Navigation line in BACKLOG.md (P2)

**Goal**: the tool writes and checks the `Go to:` line.
**Independent Test**: quickstart A1-A6.

- [X] T008 [US4] Implement the navigation line in `tools/backlog/backlog.py`: constants (`NAV_PREFIX`), `heading_anchor(name)`, `navigation_line(ov)` (item-row counts), insertion in `render_overview` (remove old `Go to:` lines above the first section, collapse blank lines, write the line + one blank line before the first section)
- [X] T009 [US4] Add the check rule `navigation` in `check()` of `tools/backlog/backlog.py` (missing / duplicated / misplaced / stale; not an `Overview.errors` entry, so `sync` repairs it)
- [X] T010 [US4] Add the line to the shared fixture `tools/backlog/fixtures/valid/backlog/BACKLOG.md` (by running the tool's sync on a copy and taking its output, then checking the fixture is check-clean)
- [X] T011 [US4] Tests in `tools/backlog/test_backlog.py`: seeded defect `navigation` in `SEEDED`; sync restores a missing / stale line; counts follow `new` → Inbox, `move` → Next, `remove`; one line only after repeated syncs; anchors of names with spaces
- [X] T012 [US4] Run `python -m unittest tools/backlog/test_backlog.py` and the backlog app's `npm test` in `tools/backlog-app`; fix regressions; record in `fix-log.md`
- [X] T013 [US4] Document the line and the rule in `specs/242-backlog-system/contracts/overview-format.md` (and the rule list in `specs/242-backlog-system/contracts/cli.md` if it enumerates check rules) and the fix of `navigation` in `.claude/skills/tandem-backlog/reference.md` §6
- [X] T014 [US4] Apply to the real backlog: `bin/backlog.sh sync`, `bin/backlog.sh check` → `TOTAL: 0`; verify the counts against `bin/backlog.sh list --section <s> --json` (`backlog/BACKLOG.md`)

## Phase 7: Polish & Cross-Cutting

- [X] T015 Validate the skill: run quickstart B1-B8 (as dry reasoning over the real items where a live skill invocation is not possible in this session) and the faithfulness review of SC-002 on at least 20 items; record results in `fix-log.md`
- [X] T016 Independent refute-first review of the whole change by a separate agent (tool diff, tests, skill text vs. contracts); fix findings of severity ≤ 5, Inbox findings ≥ 6; record in `fix-log.md`
- [X] T017 [P] Add the entry `- 470-backlog-czech-overview` to `specs/FEATURE-HISTORY.md` (area: backlog tooling) and its index row
- [X] T018 [P] Mention the operation in `CLAUDE.md` *Where things are* backlog row (one clause: `/tandem-backlog overview <item>` explains an item in plain Czech)
- [X] T019 Write `specs/470-backlog-czech-overview/closing-report.md`; final `bin/backlog.sh check` → `TOTAL: 0`; commit on the feature branch (nothing pushed)

## Dependencies & Execution Order

- Phase 1 → Phase 2 → stories.
- US1 (T003-T005) before US2 and US3 (they extend the same §2.17).
- US4 (T008-T014) is independent of US1-US3 (different files): T008 → T009 → T010 → T011 → T012 → T013 → T014.
- Polish after all stories; T017 and T018 in parallel.

### Parallel Opportunities

- US4 can be done alongside US1-US3 (tool vs. skill files).
- T017 / T018.

## Implementation Strategy

MVP = US1 (single-item overview, the maintainer's main use). Then US2, US3 (small extensions of
the same section), US4 (tool), then validation, review and closing.
