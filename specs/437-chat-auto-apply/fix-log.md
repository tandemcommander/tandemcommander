# Fix log - 437 chat auto-apply

Backlog item `item-chat-an-auto-apply-mode-that-applies-claude-s-proposals`. No maintainer
decisions on the item.

## Measurement before (d0a9bd5a, on `main`)

By reading (the item's evidence was by reading at d8a101f6; re-checked at HEAD):

- `Grep -i "auto.?apply"` over `tools/backlog-app/packages` (ts, tsx, md): no match.
- `recordProposals` (`packages/server/src/chat/proposals.ts`) records every valid block as
  `state: "open"`; the only place that applies one is `ChatService.apply`
  (`packages/server/src/chat/service.ts`), reached only from
  `POST /api/items/:slug/chat/proposals/:id/apply` (`packages/server/src/api/chat.ts`).
- `SettingsSchema` (`packages/shared/src/schemas/app-state.ts`) has no chat apply setting.
- `ProposalCard` renders the full diff for every proposal; an applied card stays expanded.
- `chat-panel.tsx` (empty state, composer note) and `chat.md` (lines 13-14, 46-47) say nothing
  changes until the maintainer applies.

The gap is present; `BL verify` recorded it.

## Baseline checks

- `npm run check` in `tools/backlog-app/` at d0a9bd5a: typecheck, lint, format clean; vitest
  `30 passed | 1 skipped` files, `590 passed | 2 skipped` tests; exit 0.

## What was built

- Shared schemas: `SettingsSchema.chatAutoApply` (default false), `Conversation.autoApply` /
  `autoApplyTold` (null), `Proposal.auto` (`pending | applied | skipped`, reason, at; null),
  `ChatAutoApplyRequestSchema`. Old files parse unchanged (defaults).
- Server (`chat/service.ts`): the effective mode (`autoApply ?? settings.chatAutoApply`) is
  remembered at `send`; `finishTurn` marks the new valid open proposals `pending` when the turn is
  `done` and the mode was on at send and is on at the end, and starts `autoApplyAll`, chained per
  item, which calls `apply(slug, id, { base: {} }, auto=true)` one by one - the *Apply* button's
  path (write queue, tray, gate, frozen item, duplicate append, staleness; never `force`). Success
  -> `auto.applied`; a tool refusal -> `refused` + `auto.skipped` with the refusal; any other error
  (stale, frozen, gate) -> stays `open`, `auto.skipped` with the reason, `rev` advanced. A stopped
  or failed reply, or a reply sent with the mode off and ended with it on, leaves its proposals
  skipped with the reason. `get()` turns a `pending` left by a stopped app into `skipped`. `send`
  awaits the item's running automatic applies first (FR-010). `applyOnce` now refuses a proposal
  decided while it waited in the item's queue (a manual click and the automatic apply cannot both
  write it).
- Claude: `proposalModeBlock` at the first message and whenever the mode changed
  (`autoApplyTold`, restored when the turn fails); `takeOutcomes` tells "applied automatically" and
  "not applied automatically: <reason>; it waits for the maintainer"; `chat.md` describes both
  modes and asks for a settled point before a decision when proposals are applied without review.
- Route `POST /api/items/:slug/chat/auto-apply { on: boolean | null }`.
- Web: the *Auto-apply* checkbox next to the composer (follows the click at once, then the
  server's answer), the mode texts (empty state, the note under the composer); `ProposalCard` shows
  a waiting proposal as "Applying automatically: ...", an auto-applied one as a collapsed line
  "Auto-applied: Change a section - Decisions" (button with `aria-expanded`, expands to the applied
  card with its diff), and a skipped one as the full card with "Not applied automatically:
  <reason>"; the settings page has the stored default.

## Measurement after

- Server tests (`packages/server/test/planning.test.ts`, block *auto-apply (feature 437)*, 11
  tests): default off / stored / read back / overridden / reset; section + fields + new item applied
  in order with three tray entries, outcomes told at once, Undo of all three; a section changed by
  hand during a slow reply -> skipped with the stale reason, the hand text kept, Apply then 409; a
  duplicate decision -> refused + reason; the frozen item -> both left with reasons; a closed gate
  (stale run lock) -> both left with the gate's reason; a stopped reply and a reply sent with the
  mode off -> skipped; an invalid block untouched and an applied card not applied twice; a restart
  with a pending proposal -> skipped, nothing written; a reset during the applies -> nothing in the
  new conversation; the mode told at the first message and on change only.
  `npx vitest run planning.test.ts chat.test.ts` -> 55 passed (44 before + 11).
- Negative control: `autoApplyAll` with `force: true` -> the stale test fails (`1 failed`);
  restored.
- e2e `e2e/us10-auto-apply.spec.ts` (Edge, fake claude): default on the settings page stored and
  read back after reload; the switch checked; PROPOSE-DECISION PROPOSE-FIELDS -> two collapsed
  "Auto-applied" lines, no Apply button, no diff until expanded, desc.md changed; expand / collapse;
  the same decision again -> "Not applied automatically: ... already holds this text" with
  *Dismiss*; axe clean; tray Undo twice -> desc.md back; the switch off -> the next proposal is a
  card with *Apply*, nothing written, the stored default still on. 1 passed.

## Checks (step 6)

- `npm run check` (tools/backlog-app): typecheck, eslint, prettier clean; vitest `602 passed | 2
  skipped` (590 before); exit 0.
- `npx playwright test` (whole e2e suite, after `npm run build`): `50 passed` (49 before + us10).
- `python tools/check_encoding.py --strict`: `TOTAL: 0 finding(s)`.
- `.\build.cmd` (Debug x64, product untouched): `BUILD SUCCEEDED`. `saltests` not run: no core or
  `src/common/` change. No UI string of the product changed: no `.slt` refresh.

## Findings fixed on the way

- The first e2e run found the switch lagging: a controlled checkbox snapped back until the server
  answered (Playwright: "Clicking the checkbox did not change its state"). An optimistic cache update
  was not enough (it lands a tick later); the switch now keeps the clicked value in local state until
  the request settles. Severity 2, fixed here; the e2e step is its test.

## Frozen item and a new-item proposal (deviation of the test, not of the code)

The fixture's live run lock of the item with the tree on `main` both freezes the item and closes the
gate ("read-only for a moment: the run ... is on main"), so the frozen-item test cannot show a
new-item proposal applied while the item is frozen: it shows both left with their reasons. The path
is the manual *Apply*'s (429 applies new items of a frozen item through the same `applyOnce`).

## Review

### Round 1 (refute-first agent) - MUST 2, SHOULD 3, NOTE 6

- M1 Decisions rewritten without review: a `section` replacement of *Decisions* (`text`) was
  auto-applied and removed the maintainer's own decision (reproduced by the reviewer). Fixed:
  `droppedDecisions` (proposals.ts) - with the automatic apply, a replacement that loses or rewords a
  current line of *Decisions* is refused before anything is written and stays a card ("it would
  remove or reword N of your decisions ..."). Test "a replacement of the Decisions that drops one
  waits" (+ the replacement of an empty Decisions is applied). Negative control (guard off) -> 1
  failed.
- M2 item unreadable at send: `seen` was `{}` and the stale guard off. Fixed: `markAutoApply` takes
  `live.item !== null`; without it the reply's proposals are skipped with "the item could not be
  read when the message was sent". Test with `tool.show` failing once; negative control -> 1 failed.
- S1 FR-010 untested: test with `chat.apply` held 1.5 s - the next message carries "1.1 applied
  automatically"; negative control (no await in `send`) -> 1 failed.
- S2 mode turned off during a reply: now skipped with "Auto-apply was turned off before the reply
  ended" and told to Claude. Test.
- S3 e2e without a new item: us10 now sends PROPOSE-NEWITEM, checks the line "Auto-applied: New
  Inbox item - export-of-the-planned-list-can-wait", the file, and its undo.
- N1 Dismiss during an apply in flight: `dismiss` now refuses (`busy`) while the proposal is being
  applied; a dismissal before the apply starts wins (apply's state check) - test in the S1 test.
- N2 the `applyOnce` re-check is a defensive belt (with N1 every other decide path is guarded by
  `applying`); kept, noted.
- N3 restart after the write but before the save: the reason now says "the app stopped during the
  automatic apply - look at the item and the change tray before applying" (no claim that nothing was
  written).
- N4 the auto-apply route created a conversation file for any slug: now `not-found` unless the item
  is on the board. Tested.
- N5 `base: {}` is the manual Apply's (429); not changed.
- N6 CLAUDE.md's Decisions rule: amended at closing (the switch and its limit).

### Round 2 (refute-first agent) - MUST 1, SHOULD 1, NOTE 5

Round-1 fixes verified by the reviewer (M1, M2, S1 guards disabled together -> 3 failed).

- M1 (new) a hand edit saved between the automatic apply's stale check and its write was written
  over (`base: {}` - the write queue checks nothing). Fixed: the automatic apply pins the item
  revision it just checked (`base.item = item.revision`); the queue then refuses with
  `changed-underneath` and the proposal waits with "the item changed while it was being applied".
  The manual Apply keeps 429's behaviour (the maintainer sees the card). Test "a hand edit saved
  between the stale check and the write" (the edit is saved inside `tool.show` right after the
  staleness read); negative control (no pin) -> 1 failed.
- S1 the N1 dismiss guard had no test. Test "a dismissal while the automatic apply writes is
  refused" (dismiss inside the same window -> 409, the proposal ends applied); negative control
  (guard off) -> 1 failed.
- NOTE 1 `droppedDecisions` trimmed lines, so a sub-point moved out to a decision of its own counted
  as kept. Now only trailing spaces are ignored; a unit check of `droppedDecisions` (sub-point moved
  -> refused; lines kept with CRLF / trailing spaces / blank lines and one added -> allowed; appends
  and other sections untouched); negative control (`trim`) -> 1 failed. A decision hidden in an HTML
  comment by a replacement that keeps its text is not detected - Claude has no reason to write one,
  and the change is in the tray; accepted.
- NOTE 2 turning Auto-apply off after a reply ended does not stop that reply's pending applies: as
  the spec decides (the mode at send and at the end of the reply); accepted.
- NOTE 3 `send` waits for the item's automatic applies without a limit (each may wait up to 30 s for
  the loop's edit lock): accepted - the message must carry their outcomes (FR-010), and the wait is
  bounded by the queue's own limit per apply.
- NOTE 4 CLAUDE.md: amended at closing (step 8.7).
- NOTE 5 a reset during an apply in flight archives the old conversation with that proposal still
  `pending` (the archive is a record only; it is never loaded as the current conversation); accepted.

### Round 3 (refute-first agent) - MUST 0, SHOULD 1, NOTE 5

The reviewer re-broke four round 1/2 fixes one at a time (each failed exactly its test), and probed
three more paths that passed: a run on another item's branch (auto-applied to `main` through the
side worktree - the pin uses the revision the queue checks there too), a run on the planned item's
own branch (the section proposal waits as frozen, the new item is applied - US2 scenario 3, which
our own fixture could not show), and a manual Apply from an old tab while the automatic apply waits
(written once).

- SHOULD 1 an auto-applied decision looked like the maintainer's own. Fixed (severity 4): the
  item's log line of an automatic apply reads `planning conversation, auto-applied: <reason>` (and a
  split-off item's evidence line says `auto-applied`), so the maintainer and a run can tell such a
  decision from one the maintainer applied; checked in the main auto-apply test (2 log lines). The
  decision line itself is not marked (it is the maintainer's to keep or edit). Accepted risk: with
  Auto-apply on, a decision Claude appends binds a run until the maintainer removes it; the prompt
  allows a decision only for a point the maintainer settled in their own words, texts of the item
  are data, every change is in the tray with Undo, and `CLAUDE.md`'s standing rule is amended to name
  the switch and its limits.
- NOTE 1 stale texts after round 2: spec *Assumptions*, contract, research, data model, tasks and
  `chat.md` updated (the pin; the restart reason; "proposals applied by them, or by the app").
- NOTE 2 `applyOnce` read the item twice: now once - the *Decisions* guard, the duplicate check, the
  staleness check and the pin come from one read (the manual path the same, one read fewer). The
  window tests now hook that one read; negative control (no pin) -> 1 failed.
- NOTE 3 a failure of the chain itself left proposals "Applying automatically…" with no button
  until a restart: `abandonAutoApply` turns every still-pending proposal into a card with "the
  automatic apply failed: <error>". Test with `autoApplyAll` failing; negative control
  (`.catch(() => undefined)`) -> 1 failed.
- NOTE 4 `dismiss` now refuses (busy) also while a manual Apply of the same proposal runs: before,
  the dismissal was accepted and then written over by that Apply - a deviation from FR-007 ("exactly
  as before") recorded as a fix of a 429 race (severity 3).
- NOTE 5 the switch stores an explicit choice until *New conversation*: as FR-002 says.

Checks after round 3: `npm run check` first run 609 passed, 1 failed - `write-channels.test.ts`
"commits at once while a loop lives" with `EPERM` on its temporary repository (the 371 test 429
records as intermittent under load); rerun alone 13 / 13 twice.

**Incident (not this feature's code):** at about 05:06 the main tree's `tools/backlog-app/node_modules`
was emptied (only the workspace links `@backlog-app` stayed) while the e2e suite ran; its last test
failed with `Cannot find package ...node_modules\zod`. No npm process was running afterwards, the
round-3 reviewer's scratch folder held no junction, and nothing in the app's code removes a
`node_modules`; the cause is unknown. Restored with `npm ci --prefer-offline` (569 packages from the
cache, lockfile unchanged), then `npm run check` 610 passed / 2 skipped, exit 0, and the whole e2e
suite 50 passed, exit 0; `node_modules` checked intact (362 entries) after the suite.

### Round 4 (refute-first agent) - MUST 0, SHOULD 1, NOTE 4

The reviewer verified the round-3 changes (the log mark off -> the main test fails; the old two
reads restored -> a decision saved by hand in the window was written twice and the round-2 window
test failed; the manual Apply's checks in the same order, 429 tests green) and checked
`node_modules` intact (362) after its work.

- S1 a long reason cut inside an emoji (`.slice(0, 300)` on UTF-16 units) left a lone surrogate in
  the log line and `backlog.py body` failed - from 429, reachable sooner with round 3's longer
  prefix; against the rule "cut at a whole character" (097-101). Fixed: `logLine` cuts on code points.
  Test: `proposalOperations` for reasons with the emoji at every position 250-290, both modes - no
  lone surrogate, at most 300 characters - and a real apply with the emoji at the cut (200, the
  stored line clean). Negative control (`.slice(0, 300)`) -> 1 failed.
- The reviewer's duplicate probe is now a test: the same decision saved by hand right after the
  automatic apply's read -> the proposal waits, *Decisions* holds one line.
- NOTE 1 the dismissal refusal during an apply is now in FR-007 (a named exception) and in both
  contracts (437, and a line in 429's `proposals.md`).
- NOTE 2 the chain's end is guarded (`.catch` before `.finally`), so `autoApplies` is always cleared.
- NOTE 3 the *Decisions* guard is line-based (an added sub-point that qualifies a kept decision
  passes, as an append can): within the decided scope; named in the `CLAUDE.md` amendment.
- NOTE 4 the maintainer's own refused attempt clears the automatic apply's older reason (one alert,
  the current one). Test; negative control -> 1 failed.

### Round 5 (refute-first agent) - MUST 0, SHOULD 1, NOTE 2

The reviewer covered round 4 (the `.slice(0, 300)` negative control fails at n=276; the chain end
guard is defensive; NOTE 4 clears only on the maintainer's own refusal; the dismissal exception
documented) and the `CLAUDE.md` amendment; `node_modules` intact (362) after its work.

- SHOULD 1 the *Decisions* guard compared lines: a replacement keeping every line but wrapped in
  `<!-- -->` (or a code block) was auto-applied and hid the maintainer's decision on the page (the
  view renders with `skipHtml`) - against the amended `CLAUDE.md` line. Fixed: a *Decisions*
  replacement is auto-applied only when the current section, line by line (trailing spaces, line
  ends and blank lines aside), is the start of the new text - a pure extension. Dropped, reworded,
  reordered, moved under another, commented out or fenced -> a card ("it would change your
  decisions, not only add after them"). This also closes the sub-point case accepted in round 4,
  NOTE 3. Unit checks for the comment, the fence, the reorder and an inserted sub-point; negative
  control (the old set check) -> 1 failed (the comment case).
- NOTE 1 the `CLAUDE.md` line now says exactly what the code does, in two lines: *Decisions* only
  extended (kept text first), marked `auto-applied` (a section or fields change in the item's log, a
  split-off item in its evidence line - the `@param` docs say so), undo in the tray.
- NOTE 2 the FEATURE-HISTORY entry is written at closing.

### Round 6 (refute-first agent) - MUST 0, SHOULD 1, NOTE 2

The reviewer confirmed the round-5 negative control (the set check -> the comment case fails),
the item's (empty) decisions and the spec's choices, and no data-loss path; `node_modules` 362.

- SHOULD 1 text added after the last decision still qualified it: in a replacement (a sub-point, a
  lazy line or an indented paragraph after the kept text) and in an append (`backlog.py body` joins
  an indented list line straight after the last entry) - the page and a run read it as part of the
  maintainer's decision. Fixed: for the automatic apply, what is added - the append, or what
  follows the kept text - must begin a new top-level list entry (`^([-*+]|\d+[.)])\s`, no
  indentation), else the proposal waits ("what it adds would read as part of your last decision").
  A section without decisions takes anything. Unit checks for the three tails in both paths and for
  `- x` / `1. x` appends; negative control (check off) -> 1 failed. `chat.md` tells Claude a new
  decision is a new top-level entry and that a qualifying one waits.
- NOTE 1 the kept text was compared without its blank lines: removing one can end a Markdown block
  differently (a `<details>` line swallowed later decisions on the page). Now the kept prefix is
  compared with its inner blank lines (only line ends, trailing spaces and blank lines at its start
  or end aside). Unit check; negative control (blank lines dropped) -> 1 failed.
- NOTE 2 the `CLAUDE.md` lines wrapped at about 115 characters: now at about 100, and the wording
  exact ("to *Decisions* only new top-level entries after the kept text").

### Round 7 (refute-first agent) - MUST 0, SHOULD 0, NOTE 3

The reviewer re-broke both round-6 guards (each failed its test), confirmed normal use is not held
back (a new entry with a nested sub-point, an append with leading blank lines, a CRLF item with an LF
proposal, the fake's PROPOSE-DECISION), and `node_modules` 362.

- NOTE 1 the check was looser than the page renders: a ten-digit "number" is no list marker, and a
  new entry straight after a paragraph or an HTML block joins it (measured with the web's
  `micromark`: `Decided so far:\n3. Mine` is one paragraph; after a list line any marker starts a
  new entry). Fixed: markers of at most nine digits; in a replacement, the added part follows a
  blank line unless the kept text ends in a list line (as `backlog.py body` joins an append). Unit
  checks for both and for the allowed forms; negative controls (`\d+`, rule off) -> 1 failed each.
- NOTE 2 `chat.md` said a qualifying proposal waits; the check is about layout. Now it says what
  waits (a change, a reorder, a sub-point or continuation line) and that a new entry narrowing an
  earlier decision is applied - so Claude proposes one only in the maintainer's own words.
- NOTE 3 the `CLAUDE.md` line: "non-empty *Decisions*" (an empty one takes any text) and "the
  item's log says `auto-applied`" (not the decision lines). Trailing spaces (a Markdown hard break)
  are ignored in the comparison - layout only; accepted.

### Round 8 (focused refute-first agent) - MUST 0, SHOULD 0, NOTE 3

The reviewer reverted `proposals.ts` to HEAD~1 in its copy (the round-7 test fails), ran the
planning tests 57 / 57, `npm run check` 613 / 2 skipped and the us10 e2e, and fed the forms Claude
normally writes (an ordered list continuing, CRLF and CR-only, a one-paragraph Decisions then a
blank line and `- Y`, a nested sub-point then `3. Mine`, a fence or a quote inside an entry, nine
digits) to `droppedDecisions` and micromark: all applied and rendered as a new entry; nothing can
drop or reword a kept decision. `node_modules` 362.

- NOTE 1 an indented last line counts as "in a list" (`IN_A_LIST` `\s+\S`), also when it ends a
  paragraph: `Decided so far:\n continued` + `3. Mine` renders as one paragraph. Accepted (limit):
  it needs the maintainer's own paragraph ending indented and an ordered marker other than 1 -
  `chat.md` asks for `- ` entries, which interrupt a paragraph; only Claude's new line is affected;
  undo in the tray. `backlog.py body` joins an append the same way (any line starting with two
  spaces).
- NOTE 2 a new entry after an unclosed HTML block in the maintainer's own *Decisions*
  (`<details>` without its end, an unclosed `<!--`) becomes part of it. Accepted (limit): the same
  reasons; nothing of the maintainer's is changed.
- NOTE 3 the comment said any entry after a paragraph joins it; CommonMark joins only an ordered
  marker other than 1 (the code refuses more - on the safe side). Comment corrected (no behaviour
  change; prettier and eslint clean, no further review needed for a comment).

Reviews: 8 rounds, MUST 2 / 1 / 0 / 0 / 0 / 0 / 0 / 0, SHOULD 3 / 1 / 1 / 1 / 1 / 1 / 0 / 0 - all
fixed with a test and a negative control, or recorded as accepted limits above.
