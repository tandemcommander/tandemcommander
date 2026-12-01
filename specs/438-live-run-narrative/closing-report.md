# Closing report - 438-live-run-narrative
Backlog item: live-run-a-narrative-view-that-tells-the-run-as-a-plain - Live run: a Narrative view that tells the run as a plain-language story in bubbles
Outcome: closed

## What changed

The backlog app's live run dashboard (and a finished run's page) has a **Narrative** view after
Story. It tells the run as plain-language bubbles, oldest first, following the live end with the
Story view's own rule (moved verbatim into `use-follow-end.ts`). Each bubble is one phase start or
one stretch of the same kind of work. It says what the run does and why, with no tool name, path or
command. Each bubble carries an icon by kind and tone, its phase (a phase bubble also shows a stepper
of the flow), and a marks graphic with a count line ("5 checks · 4 passed · 1 failed"). A failure or
a stop is drawn differently. Rules: `packages/shared/src/runs/run-narrative.ts` (`narrate`,
`tellBeat`, English and Czech).

The language is a control in the view, stored as `narrativeLanguage` in `settings.json`:
- An unknown value reads as English.
- Only a narrow `PATCH /api/settings` changes it.
- `PUT` keeps it.

Each bubble keeps the language it was first shown in. The server keeps each run's stamps
(`narrative/<run id>.json`, `GET` / `POST /api/runs/<id>/narrative-stamps`, the first stamp wins),
and the view reads them afresh each time it is shown. A failed send is held and sent again; a
refused one is sent again only with a new bubble.

The feature continues the stopped run 436 (branch `436-live-run-narrative`, left as it is). Its
work was carried over three-way onto `main`, where every file applied cleanly. The maintainer
relaxed decision 2 on 2026-12-01: re-telling a bubble across tabs or in a narrow race is accepted.

Maintainer decisions, all binding and followed:
1. The language is chosen in the app.
2. A switch applies from the next message on, and shown messages keep their language (same tab,
   reload).
3. The language is stored in the settings for every run and kept after a restart.

## Measurements (before / after, commands)

- **Before** (main d5d42ef4, by reading):
  - `RUN_VIEWS` has no narrative view.
  - `SettingsSchema` has no language field.
  - `grep -ril narrative tools/backlog-app/packages` finds nothing.
- **After:**
  - The view shows on the replayed run in e2e us7 Q3: the commit bubble is there, and no bubble
    contains a tool name, path or command. axe passes in both themes.
  - e2e `438`: a switch while the run works leaves earlier bubbles English and tells new ones in
    Czech; the last step shows within 3 s. The ended run's page and the page after an app restart
    keep the first bubble English and show the last one in Czech.
  - us7-narrative-stamps:
    - While the stored stamps cannot be read: an alert, no bubble and no send, and *Try again*
      recovers.
    - A failed send is sent again by itself; a refused one is not repeated on a timer.
    - After a switch and a reload, the bubbles shown before keep English, and a settings page
      loaded before the switch saves without undoing it.
- **All 277 recorded traces**, folded one event at a time (reviewers' scripts): no bubble vanished,
  was inserted in the middle, reappeared or changed its kind, and no bubble contains a tool word.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict`: `TOTAL: 0 finding(s)`.
- `.\build.cmd`: `BUILD SUCCEEDED`. The product sources are unchanged; there is no `saltests` run,
  no GUI probe and no `.slt` refresh, because only `tools/backlog-app/` changed and no product UI
  string.
- `npm run check` (tools/backlog-app): typecheck, lint and format OK; vitest 680 passed, 2 skipped
  (main had 613).
- Playwright: the full suite passed 51 / 51 on the merged tree before the reviews (10.2 min). The
  affected specs passed after the last fix: us7 Q3, us7 `438`, us7-narrative-stamps 4 / 4 and us8,
  7 passed (3.9 min). The suite now has 55 tests (main had 50).
- **Flake:** us8 failed 2 times in 9 runs, at about 60 s, right after the us7 specs, and passed in
  every later run (4 more runs). Not reproduced; it is recorded in `fix-log.md`.

## Reviews (findings and what was done)

There were nine refute-first reviews: 436's three (MUST 2 / 1 / 1, against the first wording of
decision 2) and this feature's six (MUST 0 / 0 / 0 / 1 / 0 / 0). Details are in `fix-log.md`
*Review*. Every fix has a test and a negative control that fails.

- **438 review 1:** scratch-note edits were told "It changed the code" (now `StoryEntry.sourceEdit`).
  Also: an e2e for 436's unreviewed fixes after its review 3; the contract, README and FR-004
  wording.
- **438 review 2:**
  - `CHANGELOG.md` / README edits were told as code changes (now `isDocumentPath`).
  - A probe bubble fixed later now says so.
  - The e2e settings step now loads the page before the switch.
  - A refused send is no longer retried every 5 s.
- **438 review 3:** a failed send was repeated on every render of a live run (now held).
- **438 review 4 (MUST):** the hold's timer was lost by a re-render, a hidden view or a cleanup
  while the send ran. Now the hold is a time kept in the run's stamps, and every effect run sends or
  arms the timer.
- **438 review 5:**
  - The retry was lost when the view was hidden while the failing send ran: a failure now wakes the
    views of the run shown at that moment.
  - A wake equal to the current state value did nothing: the wake is now a counter.
  - The hold now uses a monotonic clock.
- **438 review 6:** no MUST, no SHOULD. One record corrected (the coarse-clock control is
  probabilistic); a post that never answers is accepted as a narrow race (decision 2).
- **Incident (review 3's reviewer):** it removed its worktree with `git worktree remove --force`
  and, through `node_modules` junctions, deleted 211 tracked files of the main tree. It restored
  them (`git checkout HEAD -- tools/backlog-app/packages`, `npm ci`, `npm run build`), and the run
  verified the tree clean and the checks green. `CLAUDE.md` gained one line under *Working method*.

## Owed to a person (the lines added to the release checklist)

None. The backlog app is a development tool, and its views are covered by e2e on Edge, axe and
screenshots.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- **Severity 2:** `apiCall` / `apiBlob` (`packages/web/src/lib/api.ts`) threw a `TypeError`
  instead of an `ApiFailure` for an error answer without the server's error object. Now
  `parsed?.error?.…`, with a unit test and a negative control.
- **Severity 2 (found by 436's review 1, carried over):** a finished run whose record still said
  `running` opened at its end. The run page now re-reads such a run every 5 s.
- **Not changed (recorded):** the Story view's own measuring rule (`sourceChanged`) still counts a
  documentation edit as a source change. FR-011 keeps the Story view unchanged.

## New Inbox items (slug - title)

None.

Limits that remain:
- Stamp files are never pruned (about 2 KB a run).
- A story over 6000 entries re-keys the bubbles of its trimmed entries (no recorded trace comes
  near).
- A finished run's bubbles are all stamped the first time its narrative is opened, so a later
  switch changes nothing on that run.
- Re-telling across tabs, or in a narrow race such as a send that never answers, is accepted by
  decision 2.

No `CHANGELOG.md` entry: the backlog app is not part of the product (as for 435 and 437), and the
file has no unreleased section.
