# Closing report - 437-chat-auto-apply
Backlog item: item-chat-an-auto-apply-mode-that-applies-claude-s-proposals - Item chat: an Auto-apply mode that applies Claude's proposals without review cards
Outcome: closed

## What changed

- **Settings**: a stored default `chatAutoApply` (built-in off), editable on the settings page
  (*Loop and AI*).
- **Conversation**: its own *Auto-apply* choice. A switch next to the composer sets it through
  `POST /api/items/:slug/chat/auto-apply`; *New conversation* follows the default again.
- **Server**:
  - When a reply ends normally, with the mode on both when the message was sent and at the end,
    its valid proposals are applied one after another. They go through the *Apply* path (write
    queue, tray with Undo, gate, frozen item, duplicate append, staleness, never forced), pinned to
    the revision of the item just read.
  - A proposal that cannot be applied stays a card with its reason, and is recorded on it
    (`Proposal.auto`).
  - A *Decisions* change is applied automatically only when it adds new top-level entries after the
    kept text. The item's log marks it `planning conversation, auto-applied:`.
  - The next message waits for the applies and tells Claude the outcomes. Claude is told the mode
    (`# Proposal mode`), and `chat.md` describes both modes.
- **Page**:
  - A waiting proposal shows as "Applying automatically: ...".
  - An applied one shows as a collapsed line "Auto-applied: Change a section - Decisions",
    expandable to the diff.
  - A left one is the full card with "Not applied automatically: <reason>".
  - The empty-state text and the composer note follow the mode.
- **Found on the way**:
  - A dismissal is refused while an apply of the same proposal runs (a 429 race).
  - Log lines are cut at a whole character (a 429 defect reachable with long reasons).
- **`CLAUDE.md`**: the 429 *Decisions* rule names the *Auto-apply* exception and its limits.

## Measurements (before / after, commands)

- Before (d0a9bd5a, by reading): no auto-apply anywhere in `tools/backlog-app/packages`. Every block
  was recorded `open`, and only the apply route decided one. The texts promised "nothing changes
  until you apply".
- After: server tests in the planning block "auto-apply (feature 437)", 22 tests (the cases are in
  `fix-log.md`). Each fix has a negative control that fails: force on, no pin, no wait, guards off,
  `.slice`, the set check, `\d+`, blank lines dropped.
- e2e `e2e/us10-auto-apply.spec.ts`:
  - the default is stored and read back;
  - with the switch on, a section, a fields and a new-item proposal show as collapsed lines that
    expand to the diff;
  - a duplicate decision is left as a card with its reason;
  - axe finds no violation;
  - three Undos in the tray take the changes back;
  - with the switch off, the next proposal is a card.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `npm run check` (tools/backlog-app): typecheck, eslint, prettier clean; vitest 613 passed,
  2 skipped (590 at the start). One run had the known intermittent `write-channels` EPERM (371);
  it passed 13/13 twice on rerun.
- Playwright, whole suite: 50 passed (49 at the start).
- `python tools/check_encoding.py --strict`: TOTAL: 0 finding(s).
- `.\build.cmd`: BUILD SUCCEEDED (the product is untouched).
- `saltests`: not run (no core or `src/common` change).
- `.slt`: none (no product UI string changed).
- GUI probes: none (the app's own e2e covers the page).

## Reviews (findings and what was done)

Eight refute-first reviews:

| Round | MUST | SHOULD |
|---|---|---|
| 1 | 2 | 3 |
| 2 | 1 | 1 |
| 3 | 0 | 1 |
| 4 | 0 | 1 |
| 5 | 0 | 1 |
| 6 | 0 | 1 |
| 7 | 0 | 0 |
| 8 | 0 | 0 |

- The two MUSTs of round 1: an automatic replacement of *Decisions* removed a decision, and an item
  unreadable at send disabled the stale guard.
- The MUST of round 2: a hand edit in the window between the check and the write was overwritten.
- The SHOULDs narrowed the *Decisions* rule, step by step, to "new top-level entries after the kept
  text". The others were the log line cut inside an emoji and missing tests.
- All are fixed with tests and negative controls. Rare layouts are recorded as limits in
  `fix-log.md` (round 8).

## Owed to a person (the lines added to the release checklist)

- One line added to `manual-checks-owed-before-the-next-release`: the item chat with the real Claude.
  With *Auto-apply* ticked, a settled decision shows as "Auto-applied: Change a section - Decisions"
  and the item's log says auto-applied. Undo in the tray takes it back. Unticked, the next proposal
  is a card.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- The switch lagged: the controlled checkbox snapped back until the server answered (severity 2).
  It now keeps the clicked value locally; the e2e step is its test.
- Dismiss and Apply raced, so a dismissal was written over (from 429, severity 3). A dismissal is now
  refused while an apply runs; tested.
- A log line cut inside an emoji made `backlog.py body` fail (from 429, severity 4). It is now cut on
  code points; tested.

## New Inbox items (slug - title)

- None.

## Notes for the maintainer

- The main tree's `tools/backlog-app/node_modules` was emptied once during the run (about 05:06), as
  in 435. The cause is unknown: no npm process was running, and no junction was found in the
  reviewers' copies. It was restored with `npm ci --prefer-offline` (lockfile unchanged), and stayed
  intact (362 entries) through five later reviews.
- `git worktree list` shows old reviewer worktrees from earlier features under `%TEMP%` (rev325 to
  rev414r6). They are not this run's; prune them when convenient.
- No `CHANGELOG.md` entry: the backlog app is a development tool outside the product (as for 371,
  429 and 435).
