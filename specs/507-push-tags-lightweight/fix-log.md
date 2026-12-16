# Fix log - 507 push tags (lightweight too)

Backlog item `git-client-push-with-tags-skips-lightweight-tags`. Branch `507-push-tags-lightweight`
from `main` at `d0e6fec0`. No maintainer decisions in the item.

## Measurement before (at d0e6fec0)

Sites (by search, unchanged since the item's `55cb1f11`):
- `src/plugins/gitclient/gccommands.cpp` `CM_PUSH`: `if (r.Tags) a.push_back(L"--follow-tags");`;
  `GcForcePush`: the same.
- `src/plugins/gitclient/gcdialogs.cpp` `GcPushDialog`: `form.AddCheck(GcStr(IDS_G_PUSH_TAGS), false)`,
  `r->Tags = form.Checked(tags)`.
- Reachable: Git window > Push (toolbar / menu, `CM_PUSH`) > the dialog (quick sync off, or a branch
  without upstream) > the checkbox > Push.

Git 2.51.1 on scratch repositories `C:\tcx_m` (research.md R1-R4):
- `git push --progress --follow-tags --end-of-options origin refs/heads/main:refs/heads/main`
  with `lw1` (lightweight) and `an1` (annotated) on `main`: only `an1` pushed, exit 0.
- the same with `refs/tags/lw1 refs/tags/an1` appended: `* [new tag] lw1 -> lw1`, `an1` up to date
  (not listed), exit 0.
- `for-each-ref --merged refs/heads/main refs/tags`: `an1`, `clash`, `lw1`, `nested` (a tag of `an1`);
  not `other1` (another branch), not `treetag` (a tag of a tree).
- explicit `refs/tags/clash2` that the remote has for another object: ` ! [rejected] clash2 ->
  clash2 (already exists)`, hint "Updates were rejected because the tag already exists in the
  remote.", exit 1; the other refs of the push were updated.
- `refs/tags/*:refs/tags/*` + `^refs/tags/other1 ^refs/tags/treetag ^refs/tags/clash2`: pushed
  exactly `clash` and `lw2`, exit 0.

GUI probe `probe/probe507.ps1` on the Debug build of the unchanged tree (`build.cmd full`), hidden
desktop, `probe/result_2026-12-16_before.txt`:

| Row | Before |
|---|---|
| T5 checkbox text | FAIL - `&Push the branch's annotated tags` |
| T1 up to date, `lw1` + `an1` | FAIL - remote has only `an1`; no window, no note |
| T2 new commit + `lw2` | FAIL - branch pushed, `lw2` not |
| T3 clash | FAIL - success, `clash` / `lw3` silently not pushed |
| T4 nothing new | PASS |
| T6 force push + `lw6` | FAIL - branch forced, `lw6` not pushed |

First run of the probe: T6 met the default protection of `main` (the force push refused) - the row
uses a branch `feat` of its own now (probe fix 1).

## Decisions (autonomous run)

See the spec's *Clarifications*. Analyze: 0 CRITICAL / 0 HIGH; MEDIUM C2 accepted - the exclusion
form and the refusal are not driven by the GUI probe (a fixture would need about 1,000 tags); they
are covered by saltests (`TestGit507`) and the Git measurement above.

## What changed (commit 782c2d13)

- `src/common/salgitrules.h`: `SalGitPushTagPlan` (explicit `refs/tags/<name>` refspecs while they
  fit `SALGIT_PUSH_TAG_ARGS_BUDGET` = 24,000 characters; else `refs/tags/*:refs/tags/*` plus a
  negative refspec for every tag that is not in the branch, when that fits; else a refusal),
  `SalGitIsTagRefLine` (only `refs/tags/` names without whitespace, control characters or
  `: ^ * ? [ \`), `SalGitPushNewTags` (the `* [new tag]` lines of the push's output),
  `sgfTagExists` in `SalGitFailureHeadline` (a rejected "already exists" tag; another rejected
  line leads).
- `gccommands.cpp`: `GcPushTagsStep` - the push step's `Prepare` lists the branch's tags and all tags
  on the worker right before the push and appends the plan; a failed or cut listing fails the step
  with Git's message (nothing pushed); `CM_PUSH` and `GcForcePush` use it instead of
  `--follow-tags` when a local branch is chosen (without one, `--follow-tags` as before). A force
  push forces only the branch (under its lease); tags are never forced.
- `gcprogress.cpp`: a successful run with that step names the tags pushed (first 10, then "and N
  more") and stays open (461's rule: kept when it has something to say); a clash has its own
  heading note and does not count as a sign-in failure.
- Texts: the checkbox `Also push this branch's t&ags the remote does not have`; new 2192-2195.

## Measurement after

- `saltests.exe`: 660,143 checks, 0 failed (`TestGit507` with negative controls of the old
  `--follow-tags` arguments and the old headline: both fail the new expectations).
- Probe 507 after the fix (`probe/result_2026-12-16_after.txt`) and again on the `build.cmd full`
  build with the translations (`probe/result_2026-12-16_final.txt`, log `result_final.txt`):

| Row | After |
|---|---|
| T5 checkbox text | PASS - `Also push this branch's t&ags the remote does not have`, default off |
| T1 up to date, `lw1` + `an1` | PASS - both on the remote; window kept, note "Tags pushed to the remote: an1, lw1." |
| T2 new commit + `lw2` | PASS - branch and `lw2` pushed, note names `lw2` |
| T3 clash | PASS - "Push failed.", note names `clash`; remote `clash` unchanged, `lw3` pushed; no Pull / Force question |
| T4 nothing new | PASS - window closes by itself |
| T6 force push + `lw6` | PASS - `feat` replaced under its lease, `lw6` pushed |
| EXIT / BUGRPT | PASS / PASS |

  8 PASS, 0 FAIL, 0 NOT DRIVEN; registry export identical before / after (SHA-256 18E46BD3...E39C1).
- Regression: `specs/461-git-progress-autoclose/probe/probe461.ps1 -Only R4,R6` on the final build
  (`probe/result_2026-12-16_regress461.txt`, log `regress_461.txt`): R4 7 PASS (incl. the push whose
  hook prints - still kept with 461's note), R6 2 PASS, 451 PUSH-FAIL PASS, EXIT, BUGRPT PASS;
  0 FAIL; registry identical.
- FR-009 (as amended after review 1): the arguments of the other pushes are untouched in the diff - commit-and-push (`gccommands.cpp`
  `s.Args = {L"push", L"--progress"}` of the commit job), *New Tag*'s push (`refs/tags/<name>`),
  *Push Tag* (`GcSimpleJob(... IDS_OP_PUSH ...)`), deleting a remote tag, and the quick-sync push
  (`quick`: `--follow-tags` as before; the dialog is not shown, so the option is off).
- Encoding guard `python tools/check_encoding.py --strict`: `TOTAL: 0 finding(s)`.

Probe runner note: the hidden-desktop child must be Windows PowerShell 5.1 with its own module path
(`$env:PSModulePath` reset before `run_on_hidden_desktop.ps1`); started from pwsh with the inherited
path it fails at `Get-FileHash` right after the registry export (nothing changed), and under pwsh
the probe library's `Add-Type` does not compile.

## Translations (stop-rules §2.13, module gitclient)

- Templates exported; `.origin` of the changed `IDS_G_PUSH_TAGS` (`STRINGTABLE:55:2699`) set to
  the English fallback in the 8 enabled languages; dry run: 5 gaps per language (~363 characters).
- Merge (`--formality prefer_more`): 3,216 DeepL characters, 0 validation failures, duplicate
  accelerators 66 (the module's count before the change).
- DeepL used wrong terms (cs "vzdálené zařízení" / "značka", hu "címke", ro "Telecomanda", nl
  "Pus ook") and `IDS_G_PUSH_TAGS` is pinned already: pins in `translations/ui-overrides.json` for
  2699, 2192, 2194, 2195 in all 8 languages in the module's terminology (tag / remote / push as the
  existing texts of the module), with free accelerators (cs/sk/hu/ro T, de A, fr/es L, nl A);
  2193 ("%s and %d more") kept as DeepL wrote it. Second merge: 0 gaps, 0 validation failures.
- `python -m translate.slt --verify`: 306 files, round-trip byte-exact. `build.cmd full`:
  BUILD SUCCEEDED, 198 language modules (the gitclient `.slg` files rebuilt).

## Findings fixed on the way

None.

## Review

### Review 1 (refute-first, independent agent)

No MUST. Re-measured with Git 2.51.1 (follow-tags vs explicit refspecs, the exclusion form, a clash
inside a `--force-with-lease` push never forced, `--set-upstream` kept on a rejected tag, UTF-8 tag
names); saltests 660,143 / 0; five mutants of `salgitrules.h` run against `TestGit507` - every one
caught (3, 8, 1, 1, 1 failed checks); probe 507 on the hidden desktop 8 / 0, registry identical.

- S1 (severity 2) FR-009 said the *New Tag* push and *Push Tag* behave as before, but their failure
  line shares `SalGitFailureHeadline`: a tag clash there is now said in words. Not reverted (an
  improvement): FR-009 amended in the spec (arguments unchanged; the failure wording shared), the
  FR-009 line above reworded.
- S2 (severity 4) a failed push with tags did not name what landed (T3: `lw3` and the branch reached
  the remote, the window said only the clash). Fixed: `FinishRun` fills `TagsPushed` for a failed
  run too, `GcPwNote` puts "Tags pushed to the remote: ..." under the failure line. Probe T3 now
  requires `Tags pushed to the remote: lw3.` in the note: before the fix it would FAIL (the note was
  the clash line only, `result_2026-12-16_final.txt`), after it PASS
  (`probe/result_2026-12-16_review1.txt`, 8 / 0, registry identical). The note band is measured with
  `DT_CALCRECT`, so the second line is shown whole.
- N1 a tag moved locally (the remote has it at the old commit; `git fetch` never overwrites a tag)
  now fails every push with the box checked, where `--follow-tags` said up to date - intended (the
  item: a tag the remote has differently is reported); said in the changelog entry and the feature
  history.
- N2 a branch with too many tags for both forms is refused, `--follow-tags` pushed - the spec's
  choice (FR-007b), announced, nothing sent. No change.
- N3 a tag made between the listing and the push is pushed by the glob of the exclusion form (only
  with ~1,400+ tags). Accepted: it needs a tag made by another process in that moment; it is the
  user's own local tag, never forced, and the window names it. No change.
- N4 `CGcFrame::ShowError` had no `sgfTagExists` case (the bare tag name would be the headline; no
  push output reaches it today). Fixed: `IDS_E_PUSHTAGEXISTS` there too (`gcframe.cpp`).
- N5 lightweight tags from other sources in the branch are pushed now - what the checkbox says and
  the item asks. No change.
- N6 the quick-sync tag choice is the maintainer's question (item *Notes*): recorded as a decision
  item in the Inbox at closing.
- N7 the exclusion form and the refusal are not driven by the GUI probe - covered by saltests and
  two Git measurements (fix-log, review 1). No change.

After the fixes: `build.cmd` BUILD SUCCEEDED, saltests 660,143 / 0, probe 507 8 / 0, 461 rows R4,
R6, 451 PUSH-FAIL 12 / 0 (`probe/result_2026-12-16_regress461_review1.txt`), registry identical.

### Review 2 (refute-first, independent agent)

No MUST. Re-measured (Git 2.51.1: old arguments leave `lw1` and a UTF-8 tag `česk` local; the
new ones push them; a clash inside a `--force-with-lease --force-if-includes` push is never forced);
saltests 660,143 / 0; probe 507 8 / 0 (T3 note names `clash` and `lw3`, no question window),
registry identical; access keys of the Push dialog free in all 8 languages (the old English text
clashed with the &Push button); every `GcPwNote` path of a run without tags unchanged; every push
route's arguments unchanged except `CM_PUSH` / `GcForcePush` with a local branch.

- S1 (severity 2) a successful push whose password the store did not take (458 R2-5) kept its window
  for the tags but returned the "not remembered" note alone. Fixed: the tags of a success join the
  outcome, which leads above a kept note (`GcPwNote`); for runs without tags every return is the
  same as before (`outcome != tags` is `!outcome.empty()` when `tags` is empty). Not driven (needs a
  credential store that refuses), by reading; probe 507 8 / 0 and the 461 rows R4, R6, 451 12 / 0
  after it (`probe/result_2026-12-16_review2.txt`, `probe/result_2026-12-16_regress461_review2.txt`),
  registry identical.
- N-a the branch rejected as behind while tags landed: the Pull / Force question takes over, the
  tags are not named - Inbox (with N-e, N-f).
- N-b several clashes: the note names the first, the rest in Git's output - as specified.
- N-c a tag deleted on the remote but still local is pushed back with the box checked (fetch never
  prunes tags) - as the label says; in the changelog entry and the feature history with N1.
- N-d the changelog / history lines were not yet written - done at closing.
- N-e no local branch at all (`r.Branch` empty): `--follow-tags` stays - practically unreachable
  (the dialog picks a local branch when one exists) - Inbox.
- N-f the two `for-each-ref` reads in `Prepare` cannot be cancelled while they run (very large
  repositories only) - Inbox.

Only severity 1-3 left after round 2: no further round (the maintainer's rule of 2026-12-06 /
2026-12-08); the NOTEs above that need work go to one Inbox item.
