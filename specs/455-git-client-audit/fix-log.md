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

Every id of `research.md` is implemented as its *Decision* says, in three commits:

- `c8ec9ae5` - saltests first (`src/saltests/git455_tests.inc`, a test per pure rule: gitlinks,
  scan findings and program keys (S1, S2), global options (S3, O3, O6), lost untracked paths (D3),
  partial refusals (D4, D8, O4), restore selection (T3), terminal merge tools (P1), error message
  (O1), graph modes (O2), the `-z` history splitter (O5), sequencer kind (G1), pull / push targets
  (G2-G4), remote branch from tracking (G7), panel top (H1), safe.directory values (H2), temp
  folder names (H3), recent-list dedupe (H5)).
- `6edbf0e2` - trust scan (S1-S5), process (P2, P5, S6 pipes), parsers (O1-O6), follow-up tabs
  (T1-T3), Discard / Remove / Undo (D1-D10), Checkout / Stash / Pull / Push targets (G1-G8).
- `0cbd1ba3` - merge tool (P1), forced unload (P3), unattended close (P4), background fetch (P6),
  window-thread reads (P7), diff limits and leftovers (P8, P9), graph modes, panel spelling and
  the recent list (H1-H6).

Build after each: BUILD SUCCEEDED; saltests 647,413 checks, 0 failed (from 329,229 at the
baseline); `check_encoding.py --strict` TOTAL 0.

### Deviations from research.md (recorded, same observable result)

- **P7**: most sites wait with `GcRunPumped` / `GcPumped` (`gcframe.cpp`) instead of being
  restructured into `GcAsync`: the run goes to the worker queue and the window thread waits in
  `MsgWaitForMultipleObjectsEx`, dispatching sent, posted, paint and timer messages but **no
  input** (`PM_QS_*` filters), inside a `CGcModalScope` (the commands that check the modal depth
  refuse meanwhile) - a `SendMessageTimeout` to the window answers while Git runs. Reset (lost
  paths and the count) and the forced branch delete use `GcAsync` with a re-check of the tab
  (`ActivateTabById`) before the question.
- **P1**: an unset `merge.tool` is refused too (`IDS_E_NOMERGETOOL`): Git would otherwise guess
  vimdiff, a console tool, and the step would hang the same way.
- **P9**: the dark menu reads an item's text whole (`GcMenuItemText`, two calls of
  `GetMenuItemInfoW`) rather than cutting it at a character - nothing is cut at all.
- **G2**: a chosen branch that is a `refs/heads/` name of the remote while the local upstream is
  gone falls back to the one plain `pull` command (no plan).
- **D9**: when the index gate fails, `GcCanUndo` is false, so Edit > Undo shows the existing
  `IDS_E_UNDO_NONE`; `GcUndoEntry` itself returns `IDS_E_UNDO_UNSAFE` for a caller that skips the
  check.
- **D10**: the undo of a checkout switches back to the branch by name when `refs/heads/<old>`
  still resolves, else detaches at the old commit.

### Translations (stop-rules §2.13, module gitclient)

- Step 0: 15 new string ids (2022, 2025, 2026, 2029, 2030, 2037-2046); no changed English text
  of an existing id, so no `english_fallback` keys.
- `build.cmd` → BUILD SUCCEEDED; `build_langs.cmd --export-templates --module gitclient` → 1/1.
- Dry run: 15 unique gaps, ~1,257 chars per language (8 languages); 0 validation failures; the
  "discarded legacy: 64" and "duplicate accelerators: 24" counts are the module's earlier state.
- Real merge (`--formality prefer_more --budget 22200`): DeepL characters 10,880; 0 validation
  failures; 0 controls re-laid out (`controls widened to fit: 0`), so no layout drift.
- Read-back of all 15 x 8 texts; pinned (`ui-overrides.json`, `_feature_455`): de 2026 / 2029 /
  2030 (`Arbeitsbereich` = work tree instead of the module's `Staging-Bereich`; the menu item
  `Kontextzeilen`), fr 2029 / 2030 (`pile` / `zone de transfert` instead of the module's
  `mise en attente`), nl 2026 (the menu item left in English) and 2022 (read as removing from the
  repository), cs / sk 2044 (`podmodul` instead of the module's `submodul`), hu 2025 and ro 2022
  (informal imperative). The English 2026 was reworded before the merge to name the diff window's
  real menu items (`Options > Lines of Context`).
- Merge again with the pins: 0 gaps; `translate.slt --verify` → 306 files, round-trip
  byte-exact; `build.cmd full` → BUILD SUCCEEDED, 198 language modules. Commit `ba2c7fcb`.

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
