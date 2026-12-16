# Closing report - 507-push-tags-lightweight
Backlog item: git-client-push-with-tags-skips-lightweight-tags - Git Client: Push with tags silently skips a tag created without a message
Outcome: closed

## What changed

- The Git Client's *Push* with the tags checkbox no longer uses `git push --follow-tags` (annotated
  tags only) when a local branch is pushed: right before the push the worker lists the tags in the
  branch's history (`for-each-ref --merged=refs/heads/<branch>`) and names each one as an explicit
  `refs/tags/<name>` refspec - lightweight and annotated alike, never forced. Beyond 24,000
  characters of arguments the glob `refs/tags/*:refs/tags/*` with a negative refspec for every
  other tag is used; beyond that the push is refused with the number of tags (nothing sent). A
  failed or cut listing fails the push (nothing sent). The same for the force push (only the
  branch is forced, under its lease).
- The progress window stays and says "Tags pushed to the remote: a, b." (first 10, then "and N
  more"), also under the reason of a failed push and above a kept note.
- A tag the remote has for another commit fails the push with its own note ("The remote already
  has a different tag named X, so it was not pushed. ..."), no Pull / Force Push question; the same
  wording in the window's strip and for *New Tag*'s push and *Push Tag*.
- The checkbox reads "Also push this branch's t&ags the remote does not have".
- Rules in `src/common/salgitrules.h` (`SalGitPushTagPlan`, `SalGitIsTagRefLine`,
  `SalGitPushTagArgCost`, `SalGitPushNewTags`, `sgfTagExists`), tests `src/saltests/git507_tests.inc`.
- Texts 2192-2195 and the changed 2699 translated in the 8 enabled languages (pins in
  `translations/ui-overrides.json`).

CHANGELOG entry (the tree has no `## [Unreleased]` section - it carries the prepared 0.6.1 - so the
entry is here for the maintainer to add under the next version's heading):

```text
- **The Git Client's Push with tags silently left out a tag created without a message** (feature
  507): with *Push the branch's annotated tags* checked, a tag made in the New Tag dialog with an
  empty message (a lightweight tag) stayed on your computer while the push said it worked. The
  option now reads *Also push this branch's tags the remote does not have* and pushes every tag in
  the branch's history that the remote lacks, with or without a message; the progress window names
  the tags it pushed. A tag the remote already has for another commit is never overwritten: the
  push fails and says which tag, the other tags and the branch still go. Because of that, a tag
  you moved locally now makes such a push fail until you rename it or delete the remote one, and a
  tag deleted on the remote but still on your computer is pushed back. A branch with thousands of
  tags is refused with the number (push the tags you need with *Push Tag*). The quick-sync push
  (no dialog) still pushes no tags.
```

## Measurements (before / after, commands)

- Git 2.51.1 on scratch repositories (`fix-log.md`, *Measurement before*): `push --follow-tags`
  pushed only `an1`, not the lightweight `lw1`, exit 0; explicit refspecs pushed `lw1`; a clash
  gives `! [rejected] ... (already exists)` and the hint, exit 1, the other refs updated; the
  exclusion form pushed exactly the chosen tags.
- Probe `specs/507-push-tags-lightweight/probe/probe507.ps1` (hidden desktop, local bare remote):
  before 3 PASS / 5 FAIL (T5 text, T1 up-to-date lightweight + annotated, T2 new commit, T3 clash,
  T6 force push failed; T4 clean success passed) -> after 8 / 0, on the final build after both
  reviews 8 / 0; registry export identical every run.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict`: `TOTAL: 0 finding(s)`.
- `build.cmd full`: BUILD SUCCEEDED, 198 language modules; `build.cmd` after the review fixes:
  BUILD SUCCEEDED.
- `saltests.exe`: 660,143 checks, 0 failed.
- `python -m translate.slt --verify`: 306 files, round-trip byte-exact.
- Probe 507: 8 / 0 (after, final, review 1, review 2). Regression: 461's probe rows R4, R6 and
  451 PUSH-FAIL: 12 / 0 three times (final, review 1, review 2).

## Reviews (findings and what was done)

- Review 1: no MUST. S1 FR-009 amended (a tag clash is said in words also for New Tag's push and
  Push Tag); S2 a failed push names the tags that landed (fixed, probe T3 tightened); N4 the strip's
  `ShowError` case added; N1/N2/N3/N5/N7 accepted and recorded; N6 -> decision item.
- Review 2: no MUST. S1 (severity 2) a kept "not remembered" note hid the tags of a success - fixed;
  N-a, N-e, N-f -> one Inbox item; N-b as specified; N-c in the changelog text; N-d done at closing.
- Only severity 1-3 left after review 2: no third round (the maintainer's rule).
- Details: `fix-log.md`, *Review*.

## Owed to a person (the lines added to the release checklist)

None added to the release checklist: every probe row was driven. The maintainer adds the CHANGELOG
entry above under the next version's heading.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

None outside the review findings above.

## New Inbox items (slug - title)

- `git-client-should-the-quick-sync-push-also-push-the-tags-of` - Git Client: should the
  quick-sync push also push the tags of the branch (decision)
- `git-client-push-with-tags-three-small-gaps-left-after` - Git Client: push with tags - three
  small gaps left after feature 507
