# Closing report - 429 planning conversation, attachments, binding decisions, GitHub import

Branch `429-item-planning-chat` (from `main` `a8f3c7fc`), implemented in one interactive session
through the full Spec Kit flow (specify, clarify with the maintainer, plan, tasks, analyze,
implement) and verified by three rounds of independent testers. Nothing is pushed.

## What the maintainer gets

1. **A planning conversation per item** (the item's *Chat about this item*): Claude reads the item,
   its attachments and the repository, asks about what is unclear and proposes changes as cards -
   a section replaced or appended (*Problem*, *Evidence*, *Expected*, *Decisions*, *Approach*,
   *Notes*), header fields, a new Inbox item split off. Nothing changes until a card is applied;
   every apply is a normal change of the backlog (tray, undo, gate, frozen running item).
2. **Binding decisions**: the item's `## Decisions` section. Every autonomous run reads it first,
   passes it word for word to the specification, answers clarifications from it, follows it, stops
   with a decision item when one cannot be followed (contradicts a standing rule or another
   decision, not there at HEAD, makes *Expected* unreachable, needs an unstated public-claim
   change), leaves steps only the maintainer takes (push, release) to the maintainer, and never
   edits the section.
3. **Attachments** stored with the item in git (`attachments/`, byte for byte): chooser, drop, a
   pasted screenshot in the message box; previews; 10 MB per file, 25 MB / 100 files per item.
4. **Hold for planning / Planned - release**: the item is blocked ("being planned") while planned,
   so the loop leaves it alone.
5. **Import from GitHub** (sidebar, Inbox, New item): the open issues with what the import would do,
   a selection with edited fields, an issue by number, a label preview; **Assess the issue (AI)**
   on imported items. Both controls were missing although their server parts existed since 344.

## Maintainer decisions (spec *Clarifications*)

Transcript stays local (only applied changes and attachments reach git); manual planning hold;
10 MB / 25 MB; proposals of sections, fields and new Inbox items; GitHub import in scope.

## Evidence

| Check | Result |
|---|---|
| `python tools/backlog/test_backlog.py` | 193 / 193 (67 new) |
| `python tools/backlog/test_loop.py`, `test_traces.py` | OK |
| `npm run check` (typecheck, ESLint, Prettier, vitest) | green; vitest 589 passed, 2 skipped (as before) |
| `npx playwright test` (Edge) | 43 / 43 (3 new in `us9-planning.spec.ts`; `us4-chat` updated) |
| `python tools/backlog/backlog.py check` on the real backlog | TOTAL: 0 |
| Skill dry run (steps 3 - 4.2, three fixture items) | `probe/README.md` |
| Independent testers | round 1: four agents (tool, server / security, web UI, run integration) - 6 MUST, 28 SHOULD; round 2: two agents on the fixes - 3 MUST, 12 SHOULD; round 3: one final agent - 1 MUST, 5 SHOULD; all fixed with tests (`fix-log.md`) |

## Limits and notes

- The conversation still has Read / Grep / Glob only; Claude never writes a file.
- `replace` of an attachment keeps the existing spelling (a case-only rename is not offered).
- Names with `~` followed by a digit are refused (they look like Windows short names).
- SVG attachments preview as source text and download (never rendered in the app's origin).
- The 371 test *commits at once while a loop lives* is intermittent under the suite's parallel
  load (2 of 13 full runs; 0 of 2 on `main`; alone always green; its code is not changed here).

## Owed to a person

- A real planning session on the real repository with the real claude (the tests use a fake):
  plan an item, apply decisions, attach a screenshot, then let one autonomous run implement it and
  check that its spec lists the decisions word for word and that the plan follows them.
- A real GitHub import from the app (the tests use a GitHub stand-in).
