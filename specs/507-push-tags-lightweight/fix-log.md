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
