# Fix log - 455-git-client-audit

Backlog item `git-client-audit-stabilization` - Git Client audit: security holes, data loss,
hangs and wrong-tab actions. Autonomous run of `/tandem-backlog-implement` (2026-12-07).

## The audit (before the run)

On 2026-12-07 the maintainer asked for a deep review of the Git Client plug-in by at least five
independent reviewers, the findings consolidated and fixed through the implement process, with
robust tests. Seven reviewers ran in parallel (static analysis + experiments with Git 2.51.1 in
fixture repositories under `C:\gcrev_*`, no edits in the tree): R1 security, R2 user data,
R3 threads / lifetime, R4 parsers and pure rules, R5 UI code and text rules, R6 host integration
/ configuration / compatibility, R7 every Git operation end to end. Their reports are in the
item's `evidence/` (`review-R1.md` .. `review-R7.md`, the brief `reviewer-brief.md`), 55 raw
findings, consolidated into 48 ids (S1-S6, D1-D10, T1-T3, P1-P9, O1-O6, G1-G8, H1-H6; duplicates
merged: R3 F1 = R5 F1 = T1, R3 F6 + R2 F8 = D9, R5 F4 + R7 F10 = G8, R6 F8 in P7, R3 F10 in P4).
One reviewer (R4) wrote `graph.exe/.ilk/.pdb` into the repository root by mistake and deleted
them at once; `git status` was clean afterwards (checked by the coordinator).

The PRIVACY.md wording (R1 F7, which actions reach the network) is a public claim: decision item
`git-client-privacy-network-actions` (committed with the item, `e71249a0`), not this feature.

## Measure first (step 3, on main at e71249a0; code identical to 1bc9bf6e)

Baseline: `build.cmd` BUILD SUCCEEDED; `saltests` 329,229 checks, 0 failed.

`measure.py` (session scratchpad; replays the plug-in's exact argument lists - `GcGlobalOptions`
of `gcprocess.cpp` + the command's own arguments - with `git version 2.51.1.windows.1`, fixtures
under `C:\tc_audit_measure`):

| Id | Replay | Result |
|---|---|---|
| S1 | parent repo whose `config --local` holds nothing; embedded submodule `sub` with `core.fsmonitor = <marker.bat>`; the plug-in's status read `-c protocol.allow=never -C p status --porcelain=v2 -z --branch --untracked-files=all --renames --ignore-submodules=none` | marker written: **True** |
| S2 | `protocol.ext.allow=always`, remote `ext::<marker.bat> ext`; `fetch --progress --end-of-options origin` | marker written: **True** |
| D5 | merge with a conflict; `CM_UNSTAGEALL`'s `reset -q` | `MERGE_HEAD` before True, after **False** |
| D1 | submodule `lib` with a new commit and an uncommitted line, `submodule.recurse=true`; Discard's `restore --worktree --pathspec-from-file=- --pathspec-file-nul -- ` with `lib` | uncommitted line kept: **False** |
| G2 | remote with branch and tag `rel`; the dialog pull `pull --ff-only --end-of-options origin rel` | exit 0, branch pulled: **False** |

By code: O1 - `CGcResult::Message` drops every line `SalGitParseProgress` accepts, and that
parser accepts any line with `": "` (`fatal: ...`, `error: ...`); T1 - `GcRunJob` starts every job
in `f->Repo()` (the active tab), and `GcPullAfter` / `GcPushAfter` / the forced branch delete check
only `TabById(id) != nullptr` before starting their follow-up.

`BL verify` recorded: still present at e71249a0.

## Decisions of the item (step 3.0)

All three are about what is built (scope, no new functionality, a test per finding): binding.
None contradicts a standing rule.

## Work

(continued below as the work goes on)

## Analyze (speckit-analyze, 2026-12-07)

Run 1:
- CRITICAL C1: research.md planned "code review" instead of a test for P3, P6, P7, part of P9,
  the S6 pipe window and H6 - contradicts the binding maintainer decision 3 (every fixed finding
  has a test failing before / passing after). Fixed: each now has a probe row (slow-git wrapper,
  slow transport of 451, a Debug-only shell-delay seam for rule 143) - research.md P3-P9, S6, H6;
  tasks T002, T012, T033, T044.
- HIGH H1: FR-P4 listed "unsaved draft" as blocking an unattended close, against the
  clarification that drafts are saved at close. Fixed in spec.md FR-P4.
- MEDIUM M1: G8's rebase-on-detached and pull-with-gone-upstream had no probe row. Added to T041.
- LOW: none worth a change.

Run 2 (after the fixes): no CRITICAL or HIGH. Coverage: every FR-S1..H6 maps to a task and a
test; FR-X1 to T047-T049. Constitution: no conflict (plug-in only, ABI unchanged, no new
network use).
