# Research: feature 470

## R1. Where the overview is produced

- **Decision**: a new operation of the `/tandem-backlog` skill, executed by the agent that runs
  the skill; it reads items through the existing read-only commands `BL show <slug> --json`
  (one item, parsed) and `BL list [filters] --json` (a selection in backlog order).
- **Rationale**: the summary is language work, which the agent does; the tool already returns
  everything needed (header, all body sections, section and position). No new code, nothing to
  keep in sync, works the same in a run's tree and on `main`.
- **Alternatives considered**: a stored `## Overview` section in every item (rejected by the
  maintainer: a data migration of 322 items, a format change for every writer, and a summary
  that goes stale whenever the body changes); a translation of the backlog (rejected: one
  English vocabulary for code, specs and runs); a new tool command calling a model (rejected:
  the tool is offline stdlib Python; the skill already runs in a model).

## R2. Language

- **Decision**: Czech with diacritics by default, also for a bare command; another language only
  when the request asks for it explicitly (Clarifications 2026-12-13).
- **Rationale**: the maintainer's reading language; the choice is a run-time matter. The skill's
  general rule "answer in the language the maintainer used" stays for every other operation.

## R3. Size of a request

- **Decision**: no limit; the usual request is one item; a request for several covers all of
  them and ends with the count; on request the answer is written into one Markdown file
  (a named path, or a new file in the session's scratchpad/temp folder), never under
  `backlog/`, never overwriting without being told to.
- **Rationale**: Clarifications 2026-12-13. A file keeps a long table readable and shareable.

## R4. Navigation line - form and anchors

- **Decision**: one line, written before the first `## ` heading, after `Last triaged:` and one
  blank line:
  `Go to: [In progress](#in-progress) (0) · [Next](#next) (129) · [Decisions for the maintainer](#decisions-for-the-maintainer) (22) · [Person steps](#person-steps) (101) · [Inbox](#inbox) (70) · [Parked](#parked) (51) · [Rejected](#rejected) (16) · [Legend](#legend)`.
  Anchors are GitHub's heading ids: lowercase, characters other than letters, digits, spaces and
  hyphens removed, spaces to hyphens. VS Code's Markdown preview uses the same rule. The count is
  the number of item rows of the section (rows with an item link); hand-written rows without a
  link are not items.
- **Rationale**: a single line keeps the file's top short; the prefix `Go to:` identifies the
  line unambiguously (no other line of the file starts with it), so the tool can find, replace
  and check it. Separator `·` (U+00B7) - the file is UTF-8 and already contains `—`.
- **Alternatives considered**: a bullet list (8 lines, pushes the sections down); a table (the
  parser treats `|` lines as tables); no counts (the maintainer asked for quick orientation -
  counts are part of it; the clarification kept them).

## R5. Navigation line - writing and checking

- **Decision**: the line is derived data like the table cells: `render_overview` (used by every
  write of `BACKLOG.md`, i.e. `save_overview`) removes any `Go to:` line above the first section
  and writes the current one right before it. `check` compares the lines above the first section
  with the expected line and reports rule **`navigation`** (missing / more than one / not directly
  above the first section / differs from the expected text); the message says to run
  `bin/backlog.sh sync`. The finding is added in `check`, **not** to `Overview.errors`, because
  `sync` refuses while `Overview.errors` is non-empty and would block its own repair.
- **Rationale**: one writer (the tool), one place in code, the same model as rule `derived`.
- **Consequences checked**:
  - The loop refuses to start a run while `check` has findings (`tools/backlog/loop.py`): the
    same change runs `BL sync` on the real backlog so `main` never holds a stale line.
  - A run merging `main` (implement skill step 9): a conflict in `BACKLOG.md` already goes
    through the backlog recipe (`git checkout main -- backlog/BACKLOG.md`, re-apply with the
    tool, `BL sync`), which rewrites the line - counts can never be merged wrong. Conflicts on
    `BACKLOG.md` may become more frequent (both sides change the counts), but they are resolved
    by the existing recipe without a person.
  - The backlog app writes only through the tool and lands side-worktree changes with a hash
    compare-and-swap of the whole file: unaffected. Its tests copy
    `tools/backlog/fixtures/valid`, which gains the line, so they keep a check-clean fixture.
  - A maintainer who moves rows between sections by hand already must run `BL sync` (SKILL.md
    §0.4); the line follows then.
  - Old trees without the line (a branch of a stopped run): `check` reports `navigation`,
    `sync` repairs - no refusal anywhere.

## R6. What the overview may say

- **Decision**: summarise only what the item states (header + body); explain severity, effort,
  type and who in everyday words using the legend's meanings (`BL legend`); name related and
  depended-on items by their titles; for binding `## Decisions` say that the maintainer has
  decided how it is to be done and give the gist only when it can be stated without changing
  its meaning; never paths, `file:line`, identifiers, hashes, feature numbers without saying
  what they were.
- **Rationale**: FR-004/FR-006, edge cases of the spec; a summary that adds facts would mislead
  the maintainer's triage.
