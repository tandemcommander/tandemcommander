# Fix log - 438-live-run-narrative

Backlog item `live-run-a-narrative-view-that-tells-the-run-as-a-plain` - Live run: a Narrative view
that tells the run as a plain-language story in bubbles.

This feature continues feature 436 (branch `436-live-run-narrative`, left as it is), which stopped
after its third review found a MUST against the first wording of decision 2 ("messages already
shown are never re-translated"). The maintainer relaxed decision 2 on 2026-12-01: re-telling across
tabs or in a narrow race is accepted. 436's full record is in `436/fix-log.md` (measurement,
work, negative controls, reviews 1-3, the fixes after review 3); its plan and tasks in `436/`.

## Measurement before (main at d5d42ef4)

By reading: `packages/web/src/features/live/run-views.ts` `RUN_VIEWS` = overview, story, critical,
decisions, gallery, architecture, files, documents, trace, chat - no narrative view;
`SettingsSchema` has no narrative language; `grep -ril narrative tools/backlog-app/packages` finds
nothing. The gap still exists (`BL verify`).

## Maintainer decisions

All three binding and followed (spec *Clarifications / Maintainer decisions*). Decision 2 now reads
"messages already shown keep their language where the view can tell (same tab, reload); re-telling
across another tab or in a narrow race is accepted". 436's design keeps the stamps on the server
(the first stamp wins) and re-reads them each time the view is shown; that meets the relaxed
decision for the same tab, a reload, the Runs page and a restart, and is kept as it is - no further
cross-tab machinery.

## Carry-over (SKILL.md step 4.6)

- `main` was 17 commits past 436's merge base (c0fd7fa9), including 437 (item chat Auto-apply),
  which also changed `packages/shared/src/schemas/app-state.ts` (`chatAutoApply`) and the settings
  page.
- `git diff --binary $(git merge-base main 436-live-run-narrative) 436-live-run-narrative -- . ':!backlog' ':!specs' ':!.specify/feature.json' ':!translations'`
  (3193 lines) applied with `git apply -3`: every file applied cleanly, exit 0 (22 files; 8 new).
  `app-state.ts` holds both `chatAutoApply` (437) and `narrativeLanguage` (436).
- Comments, the e2e test name and screenshot names said "feature 436"; renumbered to 438 (436 never
  reaches `main`, so its number would point to nothing), the contract path in comments to
  `specs/438-live-run-narrative/`.

## Work

- T001 `npm run check` on the merged tree (before any change of this feature): typecheck, lint,
  format OK; vitest 34 files passed, 1 skipped; 665 passed, 2 skipped (436 had 642 on its base;
  the rest are 437's tests).
- T002 437 and the narrative share `settings.json`: 437's settings page saves with `PUT` (the whole
  form) - `PUT` keeps the stored `narrativeLanguage`; the narrative's `PATCH` merges into the stored
  settings, so it keeps `chatAutoApply`. `packages/server/test/settings.test.ts`: the "changes only
  the narrative language" case now also sets `chatAutoApply` before the `PATCH` and checks it after
  (answer and file); new case "keeps the narrative language when the settings page turns Auto-apply
  on (437)". 8 / 8 passed.
- T006 the tests against decision 2 as relaxed: the e2e `438` test checks the same page after the
  switch, the ended run's page, and the run after a restart (another port = another origin) - all
  cases the relaxed decision names (same tab, reload) or that the server stamps deliver beyond it;
  no test requires anything the decision no longer asks that the code does not deliver. The cross-
  tab reproduction of 436's review 3 (`probe/review3-repro.spec.ts.txt`) is not in the suite (it is
  a `.txt`); kept as the record. Comments that still said "a message shown is never re-translated"
  (seven places: `runs.ts`, `store.ts`, `narrative-stamps.test.ts`, `run-narrative.ts`,
  `app-state.ts`, `narrative-model.ts`, the e2e) now say what the relaxed decision says. Code
  comments that cite "review 1" / "review 2" / "review 3" mean 436's reviews (`436/fix-log.md`).
- T004 / T007 `npm run test:e2e` (web build OK, then the whole Playwright suite on the merged tree,
  nothing else running): 51 passed (10.2 min) - among them us7 Q3 (the Narrative view on the
  replay, axe in both themes) 1.2 min, us7 `438` (the language switch, the ended run, the restart)
  1.4 min, us8 (Narrative in the row, one scroll area) 54.8 s, and 437's `us10-auto-apply`.
- Step 6 checks before the review: `python tools/check_encoding.py --strict` `TOTAL: 0 finding(s)`;
  `.\build.cmd` `BUILD SUCCEEDED` (product sources unchanged - nothing to compile; no `saltests`,
  probe or `.slt` refresh: only `tools/backlog-app/` changed, no product UI string).

## Review

Reviews 1-3 of 436 are in `436/fix-log.md`.

### Review 1 of 438 (refute-first agent, at be64bfd8) - MUST 0, SHOULD 2, NOTE 5

Reproduced by the reviewer: `npm run check` 666 / 0; us7 Q3, us7 `438` and us8 passed; its own
probe (outside the repository) on a finished run: the failed read (S1) shows the alert, tells and
sends nothing, *Try again* recovers; after a switch and a reload the shown bubbles stay English; the
settings page's save keeps `cs`. Bubble keys folded one event at a time over 40 real traces (up to
2889 events, 133 bubbles): none vanished, inserted in the middle or reappeared. All three decisions
followed (decision 2 as relaxed); no data-loss path (PUT / PATCH keep every other setting; stamp
files in the state folder, name guarded by the anchored run id pattern).

- SHOULD 1 (severity 3, fixed) - every EDIT group outside the document phases was told "It changed
  the code", also a scratch note written while measuring (this run's own trace, bubble `245530:0`,
  *Checking the problem*: "It changed the code. | 1 edit" for `specify-input-….md`) - against
  FR-003's "never invent". Fixed: `StoryEntry.sourceEdit` (run-story.ts; true when an EDIT group
  changed a file `isSourcePath` counts as a source; the Story view does not show it), and
  `kindOf` tells an EDIT group outside the document phases as `edit` only with `sourceEdit`; one
  that wrote only notes, records or temporary files is routine. Test "tells only an edit of a source
  file as a change of the code (438 review)" (a scratch note while measuring, `fix-log.md` and a
  scratch note while implementing, a group of a note then a source file). Negative control: the old
  rule back -> that test fails (1 of 24). The reviewer's script on this run's trace: the bubble is
  gone; 627 events, 35 beats, vanished 0, inserted-mid 0, reappeared 0.
- SHOULD 2 (severity 4, fixed) - 436's fixes after its review 3 (the fresh read on every showing,
  the S1 alert, the 5 s retry of a failed send) had no test in the suite. New e2e
  `e2e/us7-narrative-stamps.spec.ts` on a finished run placed in the fixture: (1) while `GET
  narrative-stamps` fails: the alert, no bubble, no `POST`, nothing stored; *Try again* tells and
  stores; (2) the first `POST` fails: the stamps are stored by the view's own retry (a finished run
  gets no new bubble); (3) a switch, then a reload: the bubbles shown before stay English, the
  control shows Czech; the settings page's save keeps `cs`. 3 passed. Negative controls (built and
  run, sources restored): no retry timer -> (2) fails; `settled` always true -> (1) fails; stored
  stamps not adopted -> (3) fails (`Expected "en"`, `Received "cs"`).
- NOTE `contracts/narrative-rules.md` described the read error and the failed post as before 436's
  review-3 fixes: rewritten (and the new edit rule added).
- NOTE `README.md` claimed a bubble keeps its language "also in another tab or browser": now "after a
  reload and a restart, and usually also in another tab or browser ... re-telling there, or in a
  narrow race, is accepted"; also that a finished run's bubbles are all stamped the first time its
  narrative is opened (the reviewer's NOTE 4).
- NOTE FR-004 asked for the phase's position in the flow on every bubble; the item asks only for
  "the phase": FR-004 now says a phase bubble draws the stepper, a work bubble names its phase (the
  build matches).
- NOTE accepted limits of 436 (stamp files never pruned; stories over 6000 entries re-key trimmed
  bubbles): unchanged, named in the closing report.

After the fixes: `npm run check` 668 passed, 2 skipped (34 files, 1 skipped); `npm run build` OK;
us7 Q3 + us7 `438` + us7-narrative-stamps (3) + us8: 5 passed, us8 failed once at 60.0 s (a 60 s wait
of its replay ran out, the run right after the full us7 runs); us8 alone then passed (55.0 s) and
the same combination again 6 / 6 (3.8 min) - not reproduced, recorded as a timing flake.

### Review 2 of 438 (refute-first agent, at 9a4d7a14) - MUST 0, SHOULD 1, NOTE 5

Reproduced: `npm run check` 667 passed (one unrelated `EPERM` while deleting a temp repo in
`write-channels.test.ts`; that file alone 13 / 13); us7 `438` and the three stamps e2e tests passed
in a worktree copy; all 277 recorded traces (154 338 events) folded one event at a time: no bubble
vanished, was inserted in the middle, reappeared or changed its kind, no tool name / path / command
in any bubble in either language. Negative controls (stamps ignored, the wait gate removed, `PUT`
taking the page's language) fail their unit tests. Review 1's SHOULDs fixed (SHOULD 1 in part).

- SHOULD 1 (severity 3, fixed) - `isSourcePath` counts every repository file outside the records, so
  a `CHANGELOG.md` or README edit in the verify / review phase was still "It changed the code": 86 of
  1233 source-edit groups over all traces touched only `.md` / `.txt` / `.json` (e.g. trace
  `20261021-013306-…`, bubble `3524264:0`, review phase, only `CHANGELOG.md`). Fixed:
  `isDocumentPath` (run-story.ts: Markdown, text, `architecture/`, `help/`, `doc/`, `docs/`) - an
  EDIT group sets `sourceEdit` only for a source that is not documentation. Tests: the CHANGELOG and
  a README edited while checking join the build beat; `isDocumentPath` cases (5 documents, 4 code
  files). Negative control: the rule removed -> the edit test fails. The reviewer's scripts after the
  fix: `fold.ts` over all traces - vanished 0, inserted-mid 0, reappeared 0, kind changed 0, tech 0;
  `edits.ts` - 1139 source-edit groups, 1 with only text files (`translations/ui-overrides.json`,
  pins of the program's texts - kept as a change of the program).
- NOTE 1 (fixed) - a probe bubble whose tries all failed and were fixed later said "It tried the
  program the way a person would use it.": now "Trying the program found a problem; it is fixed and
  the program now works." / "Zkouška programu našla problém; je opravený a program teď funguje."
  Test (both languages, differs from the plain sentence); negative control: the sentence removed ->
  it fails.
- NOTE 2 (fixed) - the e2e settings-page step loaded the page after the switch, so it passed without
  the server's guard. Now the settings page is opened in a second tab before the switch and saves
  after it (waits for the `PUT`). Negative control: `PUT` taking the body's language -> the test
  fails (`Expected "cs"`, `Received "en"`).
- NOTE 3 (accepted, documented in the README) - a finished run's bubbles are all stamped the first
  time its narrative is opened, so a later switch changes nothing on that run (decision 2).
- NOTE 4 (fixed in part) - a stamp post the server refused (4xx, e.g. "too many narrative stamps")
  was repeated every 5 s: now a refused post is sent again only with the next new bubble. New e2e
  "a send the server refused is not repeated on a timer"; negative control (always retry) -> 2 posts,
  fails. The run page re-reading a record that says `running` every 5 s is kept: only the live run
  gets that outcome from the server (review 1 of 438 checked), harmless.
- NOTE 5 (accepted) - the limits already named (stamp files never pruned; stories over 6000 entries).

Finding on the way (severity 2, fixed): `apiCall` / `apiBlob` (`packages/web/src/lib/api.ts`) read
`parsed?.error.code` - an error answer that is JSON without the server's `error` object (`{}`, a
proxy) threw a `TypeError` instead of an `ApiFailure` with its status (seen while writing the
refusal test: a stubbed `{}` 500 answer). Now `parsed?.error?.…`. Test `apiCall` in
`packages/web/test/error-text.test.ts` (`{}`, not JSON, empty -> `ApiFailure` 500 `http`; a server
error object -> its code and message); negative control (the old reads) -> it fails.

After the fixes: `npm run check` 671 passed, 2 skipped; `npm run build` OK; us7 Q3, us7 `438`,
us7-narrative-stamps (4) and us8: 7 passed (3.9 min).

### Review 3 of 438 (refute-first agent, at 4124d110) - MUST 0, SHOULD 1, NOTE 4

Reproduced: `npm run check` 671 / 0; `fold.ts` over 277 traces (154 837 events): nothing vanished,
inserted, reappeared or changed kind, no tool word; 521 edit beats; us7-narrative-stamps 4 / 4 and
us7 `438` in a worktree; negative control (no `isDocumentPath`) fails the edit test. The `apiCall` /
`apiBlob` change checked against every caller that branches on the error code (`proposal-card`
`stale`, `attachments` `refused`, `item-view` `not-found`, `changes.ts` `changed-underneath`, loop
page and tray problem boxes, the narrative view's 4xx): none matches the fallback code `http`; the
server's own handlers always send the error object. 100 edit groups over all traces are now routine
instead of "It changed the code" (most `CHANGELOG.md` in verify / review; 3 READMEs in implement; no
run loses all its edit beats).

**Incident (the reviewer's, repaired by it, verified here):** the reviewer removed its scratch
worktree with `git worktree remove --force`; its `node_modules` were junctions to this tree and git
followed them - 211 tracked files under `tools/backlog-app/packages/{server,shared,web}` and this
tree's `node_modules` were deleted. The reviewer restored the files with `git checkout HEAD --
tools/backlog-app/packages`, ran `npm ci` and `npm run build`. Verified by the run: `git status`
clean and `git diff HEAD` empty; no reviewer worktree left registered; `node_modules` and
`packages/web/dist` present; `tsc` of shared and web OK and the full `npm run check` below green.
(The same trap as 437's record: reviewers' copies must remove the `@backlog-app` junctions with
`rmdir` first and never use `git worktree remove --force`.)

- SHOULD 1 (severity 2, fixed) - a failed or refused stamp send was repeated on every render of a
  live run, not "only with the next new bubble": `markUnsaved()` re-armed the send effect, which runs
  whenever `bubbles` changes (nearly every trace event). The reviewer's jsdom count over the replay's
  growing story: 20 sends on a 422 or a 500, 8 on a 200. Fixed: `RunStamps` holds a failed send
  (`held`) until a new beat is stamped or the view's 5 s timer calls `retry()` (not for a refusal).
  Tests: `narrative-stamps.test.ts` (held after a failure; sent after `retry()` or a new stamp); new
  component test `packages/web/test/narrative-view-sends.test.tsx` (jsdom, `NarrativeView` over the
  replay's story in about 20 renders, posts counted: a 422 and a 500 send no more often than a 200).
  Negative control (no hold) -> both fail (component test: `422: expected 21 to be less than or
  equal to 15`).
- NOTE 1 (not changed) - the story's own measuring rule (`sourceChanged`, ends the expected-failure
  window) still counts a documentation edit as a source change, now unlike the narrative's
  `sourceEdit`. Pre-existing (`main`), it decides what the Story view shows - FR-011 keeps the Story
  view unchanged; recorded only.
- NOTE 2 (accepted) - the language switch is optimistic: a `PATCH` that fails leaves the bubbles told
  in that short window in the new language (decision 2: a narrow race is accepted).
- NOTE 3 (accepted) - `readJson` returns `{}` on any read error, so after a transient read error a
  post could rewrite a run's stamps with only the page's own: the worst case is a bubble re-told in
  another language (decision 2 accepts re-telling), never lost user data.
- NOTE 4 (accepted) - the known limits.

After the fixes: `npm run check` 674 passed, 2 skipped (35 files + 1 skipped); `npm run build` OK;
us7-narrative-stamps 4 / 4.

### Review 4 of 438 (refute-first agent, at ac583143) - MUST 1, NOTE 2

- MUST 1 (fixed) - review 3's hold broke its own retry: the 5 s timer lived in the send effect, which
  is cleaned up whenever `bubbles` changes (nearly every trace event of a live run, most of them
  joining the current bubble - no new beat to clear the hold), when the view is hidden, and while
  the `POST` is still running (the `catch` then saw `gone` and armed nothing). After one failed send
  the stamps could stay unsent for the page's life even with the server back - and then a switch and
  a reload re-told those bubbles (decision 2's binding reload case). The reviewer's jsdom
  reproduction (`%TEMP%\rev438keep\zz-review4-loss.test.tsx`): a finished run, the first send fails,
  the view hidden and shown within 5 s -> nothing stored; a live run re-rendering every second
  without new beats -> nothing stored; both pass on the commit before.
  Fix (the reviewer's suggestion): the hold is a time kept in `RunStamps` (`holdUntil`: now + 5 s
  after a failure, `Infinity` after a refusal, 0 when nothing is held; cleared by a new stamp);
  `takeUnsaved(now)` sends only once that time has come; every run of the send effect either sends
  or arms a timer for `retryIn(now)`; a failed send always asks for a new look (`setRetryAt`), also
  when its effect was cleaned up meanwhile, so the effect then mounted arms the retry.
  Tests: `narrative-stamps.test.ts` (held until the time; `retryIn`; a new bubble ends the hold; a
  refusal has no time); `narrative-view-sends.test.tsx` three new component cases - the view hidden
  and shown again, a live run re-rendering without new beats for 7 s, a re-render while the failing
  send runs (300 ms) - each stores the stamps. Negative control: the model and view of ac583143 ->
  the three cases fail (3 of 5), review 3's counting case still passes on both.
- NOTE 1 - in development `StrictMode` runs every effect twice, so a first failure never got a
  timer: the same cause, covered by the same fix (the re-render-while-sending case).
- NOTE 2 - what the reviewer checked and found in order (callers of the stamps routes, `useFollowEnd`,
  `PUT` / `PATCH`, the run page's 5 s refetch does not change `entries`).

After review 4's fix: `npm run check` (lint fixed: two `@returns`) and the web tests 26 / 26 (5 in
`narrative-view-sends.test.tsx`); `npm run build` OK; us7 Q3, us7 `438`, us7-narrative-stamps 4 / 4
passed; us8 failed once at 1.0 m in that combined run. **us8 flake:** us8 failed 2 times in 9 runs
of this feature (both at about 60 s, both right after us7 + us7-narrative-stamps, the error text lost
when the next run rewrote `test-results`), passed alone and in every later run: us7 + us8 twice
(`--repeat-each=2`, 6 / 6, 7.1 min) and us7 + us7-narrative-stamps + us8 twice (14 / 14, 8.0 min;
us8 55.5-55.6 s each). Not reproduced; its 60 s wait is the story's overflow poll of 419, which the
feature does not change - recorded as a timing flake, not fixed.

### Review 5 of 438 (refute-first agent, at e4f78300) - MUST 0, SHOULD 1, NOTE 2

Reproduced: review 4's reproduction passes; the three review-4 cases fail on ac583143's model and
view (3 of 5); `npm run check` 677 passed; `npm run build`; us7-narrative-stamps 4 / 4. No loop: a
refused send is posted once in 7 s; a server answering 500 gets a post about every 5 s; a timer firing
a millisecond early re-arms 1 ms; `setRetryAt` after unmount does nothing. Review 3's no-send-per-
render case still passes.

- SHOULD 1 (severity 3, fixed) - the retry was lost when the view was hidden *while* the failing send
  ran: the Narrative tab unmounts (no `forceMount`), the new instance's effect found nothing unsaved
  (the send had taken it) and armed nothing, and the failure's `setRetryAt` went to the unmounted
  instance. Reviewer's case A: the first post fails after 1.5 s, the view unmounted at 200 ms and
  shown again -> `posts 1, stored 0`.
- NOTE 1 (fixed) - the wake was `setRetryAt(Date.now())`: a value equal to the current one renders
  nothing, so a retry and its failure in one clock tick (a coarse clock, e.g. 100 ms) left the stamps
  held. Case B -> `posts 2, stored 0`.
- NOTE 2 (fixed) - the hold used the wall clock; a clock set back stretched the wait.

Fix (the reviewer's suggestion): the run's `RunStamps` keeps the wakers of the views now shown
(`onWake`, removed at the effect's cleanup); `markUnsaved` wakes them - the view shown at the moment
of the failure, not the one that sent; the wake is a counter (`setWakes((n) => n + 1)`), so every
wake renders again; the hold's clock is `performance.now()` (`clock()`).
Tests: `narrative-stamps.test.ts` "wakes the views shown when a send failed, not the ones gone";
`narrative-view-sends.test.tsx` case A ("hidden while it ran") and case B ("a coarse clock":
`performance.now` and `Date.now` rounded to 100 ms, two failures, 12 s). The retry cases now wait
outside `act()` as a page does (a 12 s `act()` held the timers' state updates until its end - case B
failed with the fix inside one `act()`). Negative controls: HEAD's (e4f78300) model and view -> case
A and case B fail (`posts 1` / `posts 2: expected 0 to be greater than 0`); ac583143's -> the three
review-4 cases and case A fail (4 of 7), so the new wait style keeps review 4's controls.

After the fixes: `npm run check` 680 passed, 2 skipped; `npm run build` OK; us7 Q3, us7 `438`,
us7-narrative-stamps 4 / 4 and us8 (55.4 s): 7 passed (3.9 min).

### Review 6 of 438 (refute-first agent, at 0986d9a4) - MUST 0, SHOULD 0, NOTE 2

Reproduced in a worktree copy: `npm run check` 680 / 0; reviews 4 and 5 reproductions pass; `npm run
build`, us7-narrative-stamps 4 / 4. Its own cases (`%TEMP%\rev438r6\zz\zz-review6.test.tsx`), all pass:
two views of one run at once (stamps stored, at most 2 posts, 2 wakers while shown, 0 after
unmount); `StrictMode` (1 post at first, the failed send repeated once and stored, no leaking
waker); view A hidden while its send fails and view B of the run shown -> B sends; a story
re-rendering every 20 ms during a failing send -> stored, the last post carries every stamp; a post
that never answers (NOTE 2). Negative controls on e4f78300's model and view: its two-views,
`StrictMode` and other-view cases fail. A wake during render cannot happen (`markUnsaved` only in a
promise's `catch`). All three decisions followed; no data-loss path.

- NOTE 1 (record corrected) - case B ("a coarse clock") is a probabilistic negative control: on
  e4f78300 it failed 4 / 4 alone (`-t "coarse clock"`) but passed once with the whole file, since the
  old bug needs the retry and its failure in one 100 ms tick. The claim in *Review 5 of 438* ("case A
  and case B fail") holds for case B only when run alone; case A and the "wakes the views shown" unit
  test fail reliably.
- NOTE 2 (accepted) - a stamp post that never answers (no timeout in `apiCall`) is not sent again
  until a new bubble; a switch and a reload of a finished run could then re-tell those bubbles - with
  the local server a narrow race, which decision 2 accepts. A 401 after an app restart is handled like
  a refusal and ends in a page reload anyway.

Review rounds of this feature: 6 (MUST 0 / 0 / 0 / 1 / 0 / 0); with 436's three (MUST 2 / 1 / 1)
nine in all.
