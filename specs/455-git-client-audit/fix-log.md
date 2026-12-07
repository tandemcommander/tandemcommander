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

## Proof (T047, T049)

The probe: `probe/probe455_lib.ps1` (fixtures under `C:\tc455_probe`, a `GIT_CONFIG_GLOBAL`
fixture, marker programs, the slow-git wrapper as the plug-in's Git path), parts
`probe455_a.ps1` .. `probe455_e.ps1`, each on the hidden desktop with the registry backed up and
restored (identical SHA-256 after every run), and `s3_replay.ps1` (Git only, no window).
Builds: **after** = `build\tandemcommander\Debug_x64` (HEAD); **before** = a copy of that tree
with `gitclient.spl` built from `e71249a0` (the plug-in before 455); **before-P9** = the same copy
with the 455 plug-in whose `CGcModalScope` around the Explorer call is removed (the seam of
P9-SHELLSCOPE does not exist before 455). Results: `probe/result_after.txt`,
`result_negative.txt` (parts A-D), `result_after_e.txt`, `result_negative_e.txt`,
`result_negp9_e.txt` (part E), `result_s3_replay.txt`. Every part: LEAKS, EXIT, BUGREPORTS PASS
on every build.

The first form of five rows passed on the **before** build too - each a finding of the probe
(CLAUDE.md: a negative control that does not fail): D10-UNDOCHECKOUT (a plain checkout back works
with both argument lists - the defect needs a deleted branch and a path of its name), H2-OWNERSHIP
(opened from a subfolder - the defect needs `.git`), P3-FORCED (a fetch is cancelled by the old
code too - the defect needs a write), P8-BIGDIFF (43 MB is read whole by both; only the memory
differs), S3-LAZY (`GIT_NO_LAZY_FETCH=1`, which Git 2.51 honours, stops the lazy fetch with the
old guard too). Part E and the replay rebuild each with the defect's condition; the first forms
stay as regression rows. G4-PUSHDEST passes on both by design (QuickSync's plain `git push` -
Git applies `pushRemote` itself); G4-PUSHDIALOG is the row of the fix.

| Id | Test | Before | After |
|---|---|---|---|
| S1 | saltests `TestGitTrust455` (gitlinks, scan findings); probe S1-FSMONITOR, S1-FILTER | marker written by the submodule's fsmonitor (6 runs) / clean filter (3) | no marker; the trust question lists the submodule keys |
| S2 | saltests (program keys); probe S2-EXT, S2-CRED | ext:: marker on Fetch, no question; credential helper not listed | no marker; both listed by the trust question |
| S3 | saltests `SalGitReadGuardArgs`; `s3_replay.ps1` S3-OLDGUARD / S3-NEWGUARD; GUI S3-LAZY | without `GIT_NO_LAZY_FETCH` the old guard runs the ext:: promisor (marker) | the new guard: "transport 'ext' not allowed", no marker |
| S4 | saltests (hook value = size:time) | - (rule new) | finding sets differing in a hook's content hash differently |
| S5 | saltests `SalGitRedact` (token as user name) | - | redacted |
| S6 | saltests `SalGitLfsTrackArgs`; probe S6-UPSTREAM (S6-LFSCWD not driven, below) | Track with a local branch `origin/x`: upstream not set | `origin` / `refs/heads/x` |
| D1 | probe D1-SUBMODULE | the submodule's uncommitted line lost | kept; "Submodules were left out" |
| D2 | probe D2-SUBMODULE | the submodule's untracked file deleted | kept; refused with `IDS_E_REMOVESUBMODULE` |
| D3 | saltests `SalGitResetLostUntracked`; probe D3-RESETHARD | snapshot without the untracked paths in the way | snapshot holds `dir`, `foo/bar` |
| D4 | saltests `SalGitPartialRefusal`; probe D4-CONTEXT0 | no refusal shown (nothing staged, silently) | the context refusal shown, index unchanged |
| D5 | probe D5-UNSTAGEALL | `MERGE_HEAD` gone (the merge ended) | merge kept, `new.txt` unstaged |
| D6 | probe D6-SPARSE | Undo of Stage turned the out-of-cone `S` entries into `H` | `S` kept |
| D7 | probe D7-ITA | an empty `ita.txt` left in the index and on disk | treated as untracked: to the Recycle Bin |
| D8 | saltests on a parsed rename diff | - | refused (`IDS_DF_REFUSE_RENAME`) |
| D9 | probe D9-LOCKED (index.lock held by the wrapper) | Undo offered and run with an empty IndexAfter | "There is no operation to undo." |
| D10 | probe D10-DELETED (part E) | Undo ran `checkout -- old` as a path: the file's change lost | `switch --detach ... old` refused by Git, the change kept |
| T1 | probe T1-FORCEPUSH, T1-DIVERGED | the follow-up question and run on the active tab B (B's branch merged) | asked on tab A, A merged, B unchanged |
| T2 | probe T2-MODAL | the diff window staged a line under an open question | refused (beep), nothing staged |
| T3 | saltests `SalGitRestoreSelection`; probe T3-REFRESH | after a refresh the diff showed another file (`a2.txt`) | the selected `b.txt` |
| P1 | saltests `SalGitTerminalMergeTool`; probe P1-VIMDIFF | the Resolve step busy after 5 s (vim waiting unseen) | refused with `IDS_E_MERGETOOLTERMINAL` |
| P2 | probe P2-HOOK (a hook that backgrounds a sleeper holding the pipes) | busy 31.0 s | 3.0 s |
| P3 | probe P3-FORCEDWRITE (part E) | after the force-unload Yes the program did not end (still running after 35 s), the stash went on | ends with code 0, no Git process left |
| P4 | probe P4-UNATTENDED | the property never set on an idle window (0) | 1 when idle, 0 during a fetch |
| P5 | probe P5-DETACHED | the hook's background child killed with the job (marker missing) | marker written |
| P6 | probe P6-BGFETCH | closing the window killed the background fetch (origin/main old) | the fetch ends |
| P7 | probe P7-RESETCOUNT, -AMEND, -PULLCFG, -AUTOSTASH, -OWNERSHIP (slow-git 4 s, `SendMessageTimeout` 1 s) | WM_NULL not answered (1004-1013 ms timeouts) | answered in 0-10 ms |
| P8 | probe P8-BIGDIFFMEM (part E, a 170 MB diff) | peak working set +677 MB | +63 MB, the too-large notice |
| P9 | saltests; probe P9-HISTCANCEL, P9-SHELLSCOPE (part E, seam) | the superseded `log` never ended; WM_CLOSE inside the shell call destroyed the window (`alive=0`, before-P9 build) | ended within 1.5 s; `alive=1`, closed after the call |
| O1 | saltests `SalGitErrorMessage` | - | `fatal:` / `error:` lines kept |
| O2 | saltests graph modes, 10,000 first-parent rows | - | lanes bounded |
| O3 | probe O3-ENCODING | an `encoding` header in the commit object | none, UTF-8 bytes |
| O4 | saltests on a captured combined diff | - | refused (`IDS_DF_REFUSE_COMBINED`) |
| O5 | saltests 0x1e in name and subject | - | parsed whole |
| O6 | probe O6-PREFIX (`diff.noprefix` / mnemonic prefixes) | the line staged into `sub/a.txt` (wrong path) | `a.txt` |
| G1 | saltests `SalGitSequencerKind`; probe G1-SEQUENCER | the second pick left in the sequencer | both picks applied |
| G2 | probe G2-TAGNAME | the tag's commit pulled | the branch |
| G3 | probe G3-LOCALUPSTREAM | nothing pulled | `work` = `main` |
| G4 | saltests `SalGitPushDest`; probe G4-PUSHDIALOG | dialog defaulted to origin, pushed there | `backup`, pushed there |
| G5 | probe G5-MERGEMSG | `# Conflicts:` lines in the message | stripped |
| G6 | probe G6-TAGHASH | the `#123 fix` line dropped from the tag | kept |
| G7 | saltests `SalGitRemoteBranchFromTracking` | - | mapped / refused |
| G8 | probe G8-CHECKOUTSHA, G8-STASHNOTHING | a typed SHA not checked out; Stash with nothing said nothing | detached at it; "no local changes to put aside" |
| H1 | saltests `SalGitPanelTop`; probe H1-SUBST | Show in Panel went to `C:\tc455_probe\c_h1` | `Q:\c_h1` |
| H2 | saltests `SalGitHasPathValue`; probe H2-INSIDEGIT (part E) | opened from `.git`: 4 questions, 4 `safe.directory` entries, no tab | 1 question, 1 entry, the repository opens |
| H3 | saltests `SalGitTempFolderName` | - | two requests, two folders |
| H5 | saltests `SalGitDedupeRecent` | - | one entry per path |
| H6 | probe H6-TITLE (+ source check) | `SetWindowTextW(HWindow)` in `gcdiffwnd.cpp` | `SplSetWindowTitleW` only |

"-" in *Before*: the rule is new in 455, so its saltests do not compile at `e71249a0` (the test
fails before by construction).

**NOT DRIVEN** (no claim of a probe result; the fix stands on the code and its pure rules):
- P9-GITDIR - a `gitdir` file naming a path longer than 4,095 characters: Git for Windows cannot
  create or use a linked worktree there in a probe.
- G7-REFSPEC - the command takes its target from a remote-tracking row of the sidebar; the probe
  cannot focus such a row (no published row kind). The mapping is covered by saltests.
- H4-SUBSTFOCUS - first recorded here as not built; driven since review round 2 in
  `probe455_f.ps1` (a SUBST drive: Git resolves it), failing on the plug-in before 455.
- S6-LFSCWD (part E) - the version runs start in the folder of `git.exe`: on both builds the
  wrapper logged no `version` run - the plug-in detected Git once at its start, before the probe
  made the wrapper the Git path; driving it needs the Options dialog's detection (as P9-DETECT).
  The fix stands on the code (`GcRunVersion`, `gcgit.cpp`: the folder of the candidate, discovery stopped above it).
- S6-PIPES, P9-DETECT (named by research.md) - not built: S6-PIPES needs a concurrent start of two
  runs at one moment (research.md already noted it may not fail before), P9-DETECT drives the
  Options dialog's detection while a refresh runs.

### Regression probes of 449, 451, 452 (T048)

The GUI probes of the features the plug-in was built in, run on the **after** build and - for
every row that failed - on the **before** build (`e71249a0` plug-in) to tell a 455 regression
from an older failure.

| Probe | After (first run) | Before | Verdict |
|---|---|---|---|
| 449 I1 | 2 FAIL (HISTORY-TIME light/dark, 1.6-1.9 s of a 1 s limit) | the same 2 | older: the Debug build's timing |
| 449 I2 | 1 FAIL (SIGNOFF) | 0 / 1 / 0 in three runs | **probe race**, older: Stage All is disabled (a beep) until the window's status shows the appended change; a refresh still running from before the append misses it. Measured with a diagnostic copy: `staged=0`, the file still ` M`, the toolbar's Stage All disabled. The probe now refreshes until the window shows the change: after 0 FAIL |
| 449 I3 | 6 FAIL | 3 (PULL-FF, PULL-REMEMBERED, PULL-CFG: the 451 run window left open "done") | PULL-ASK / PULL-THEN-PUSH / EXIT once: the question raced the run window's creation (the probe took the new run window for the question); a second run: the same 3 as before |
| 449 I4 | 10 FAIL | 9 | **CHECKOUT: a 455 regression, fixed** (`c794c3e2`): the Checkout dialog's list predated the refresh after BRANCH-CREATE, the typed `main` fell through to the G8 path and asked to detach HEAD at `main` (left open: EXIT failed). Now a typed name is a local branch, a remote-tracking branch, a tag, only then a commit (`SalGitTypedRefCandidates`, saltests `TestGitOps455`). Second run: CHECKOUT, DELETE, EXIT pass; the rest (CHERRY-PICK .. CONTINUE) fail on both builds - the probe answers one dialog where these commands ask two, its later rows follow from the state |
| 451 | 1 FAIL, then a SAFETY stop | 2 (RESTORE, QUICK) | **by design of S2**: the fixture's remote is an `ext::` URL, so opening the repository asks "Run the Repository's Programs?" - the probe never answered it and no tab opened. The probe now presses Trust and Open (at the start and for the clone of the same URL); its pull references are plain `git pull` (G2/G3: the window pulls the upstream as Git's own `git pull`, so the fetch is `fetch ... origin` and the reflog text has no `origin main`). Then (with the merge reference fixed too) after 4 FAIL, before 6 (its two pull references now spell the plain pull the old window did not run): RESTORE, QUICK, PULL-ONE-STEP (a background fetch holds the tab when the pull is asked), EXIT (its "Another operation is running" box) fail on both builds |
| 452 | 1 FAIL (RESTART) | the same | older |

Results: `probe/regression/` (`after_*`, `before_*` the first pair; `after2_*`, `after3_*`,
`before2_451_probefix`, `i2_repeat_*` the reruns). `inventory.py` of 452 on the tree's
`src/plugins/gitclient`: 141 commands, 54 shortcuts, 4 hints, 2 help checks, 3 plugin items,
0 failures (`probe/result_inventory.md`). The *after* / *before* files of T047 are named
`result_after*.txt` / `result_negative*.txt`.

The older failures are not 455's (the item is the Git Client's stabilization, not its probes'):
they go to the *Inbox* as one leftover item (`git-client-gui-probes-of-449-451-and-452-fail-rows-on-the`, severity 3, `leftover:455`): fixing six probes of three features is outside this item, whose subject is the plug-in.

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

## Review

### Round 1 (independent refute-first agent, 2026-12-07)

Reviewed `git diff main...455-git-client-audit` at `b87ee95b`, replays with Git 2.51.1 in its own
fixtures (`%TEMP%\rv455`), saltests 647,423 / 0 failed, no edits in the tree (`git status` clean
afterwards). Confirmed as holding: S1/S2 (gitlinks by `ls-files -s`, nested submodules, reparse
points and caps as findings, `protocol.ext.allow=never`), S3, O5 (`-z` records replayed), G1, P2,
T1 for the listed follow-ups, D5, D10, D1/D2 for Discard and Remove.

| Id | Sev | Finding | Done |
|---|---|---|---|
| MUST M1 | 7 | 455 made the follow-ups of a checkout, pull, push, forced branch delete and reset switch to their own tab (`ActivateTabById`) - also when they run inside another question of the window (its dialog loop, the P7 wait `GcPumped`). A Discard (Merge, Rebase, ...) waiting in its question in tab B then ran in tab A, the tab the follow-up switched to. | `ActivateTabById` never switches while `GcModalDepth > 0` (the follow-up's question is asked over the shown tab; its job carries its own `TabId` already); the Pull button of the rejected-push question (it starts `CM_PULL`, which takes the active tab) waits with the new `WhenNoModal` (held like `WM_GC_OPENPATH`, timer 10) and needs the tab active (`mustBeActive`); the typed-name Checkout path re-runs `CM_CHECKOUTREF` only when its tab is still the shown one. Probe `M1-MODALTAB` |
| MUST M2 | 6 | D9's gate refused the whole Undo when an index tree was missing - but `write-tree` always fails on an unmerged index, so Undo of every Resolve (Use Mine / Theirs, merge `-m`) and of Discard / Remove / Reset during a conflict was refused, against the texts that promise Undo. | The gate (`SalGitUndoIndexGate(op, before, after, hasSnapshot)`) refuses only an undo that is nothing but its index part (stage, unstage, stop tracking); discard / remove / resolve with a file snapshot and reset are offered; the index part itself (`indexBack`) runs only with both trees (`SalGitUndoIndexPart`) - never `read-tree` over an index nobody checked. saltests rewritten (the old check at `git455_tests.inc:177` asserted the defect); probe `M2-RESOLVEUNDO` |
| MUST M3 | 6 | Reset Hard ran `reset --hard <oid>` without `--no-recurse-submodules`: with `submodule.recurse=true` the submodule's uncommitted work was thrown away (the snapshot leaves submodules out on purpose) - against D1/D2 of the spec. Use Mine / Theirs (`checkout --ours/--theirs`) and the merge `checkout -m` lacked the flag too. | `--no-recurse-submodules` on the reset, both checkouts and the undo's `reset --soft/--keep`. Probe `M3-RESETSUB` |
| SHOULD S-1 | 2 | P7: the ownership dialog's `config --add` and `config --global --get-all safe.directory` still run on the window's thread (only the discovery moved to a worker). | Inbox: `git-client-ownership-question-and-unload-still-wait-on-git` (severity 2; not data or security - the maintainer's rule sends severity 1-3 to the Inbox) |
| NOTE P6 | 2 | A normal unload waits up to 10 s for a background fetch (`GcWorkersStop(10000, FALSE)`) where it cancelled before. | Inbox, in the same item as S-1 |
| NOTE S1 edge | 2 | For an untrusted repository whose submodule the scan could not resolve, only the status read passes `--ignore-submodules=dirty`; `diff --name-only HEAD` (Reset's lost paths) and the diff window still enter it (its programs were never read, so not neutralized). | Fixed (security-relevant, cheap): every scan marker adds `diff.ignoreSubmodules=dirty` to the neutralizing values (`SalGitNeutralizeArgs`); replayed with `GIT_TRACE`: `git diff --name-only HEAD` with a dirty submodule starts 1 process in it by default, 0 with the value; saltests |

Not done from M1's proposal: giving every command a `TabId` at its start. With the switch held
under a question no command's question can change the shown tab any more, and `GcPumped`
dispatches no input (`QS_POSTMESSAGE | QS_PAINT | QS_TIMER` only), so the person cannot switch
either; recorded, not built.

Checks after the fixes: `build.cmd` BUILD SUCCEEDED; saltests 647,427 checks, 0 failed.

Proof of round 1's fixes - probe `probe/probe455_f.ps1` (rows M1-MODALTAB, M2-RESOLVEUNDO,
M3-RESETSUB; hidden desktop, registry restored identical):

| Build | Result | File |
|---|---|---|
| the 455 tree before these fixes (`b87ee95b` plug-in in a copy of the Debug tree) | 3 FAIL: Discard ran in A (A's `a.txt` lost, B's kept), Undo answered "There is no operation to undo.", `sub\a.txt` lost its line | `probe/result_negative_f.txt` |
| after (final build, with the S1-edge change) | 0 FAIL | `probe/result_after_f.txt` |

Regression on the final build: parts A and B of the 455 probe again - 0 FAIL each
(`probe/result_after_review1_a.txt`, `_b.txt`; T1-FORCEPUSH and T1-DIVERGED still show the
question in its own tab when no other question is open). saltests 647,430 checks, 0 failed.

### Round 2 (independent refute-first agent, at `89848640`)

Confirmed as holding: M1 (every follow-up job carries its `TabId`), M2 (the gate no longer fails
open; files are written only after the `FilesAfter` check; Resolve's undo touches only its own
paths), M3 (the flags are there, Git accepts them). saltests 647,430 / 0 failed; replays with
Git 2.51.1; no edits in the tree.

| Id | Sev | Finding | Done |
|---|---|---|---|
| MUST-1 | 6 | A repository opened while a question is open: its discovery's end (`OpenPath` -> `GcAddRepoTab` -> `ActivateTab`; also `GcOpenWithSafeDir`) made the new tab the active one inside the question's loop or a `GcPumped` wait, so a command waiting in its question (Discard: `GcRunJob` with `TabId` 0 takes `f->Repo()`) ran in the new tab. Existed before 455 (452 held only `WM_GC_OPENPATH` and the not-a-repository page); 455's P7 waits add more points. | The whole end of the discovery (tab, trust / ownership question, page, error) is held with `WhenNoModal` while a box is open (`CGcFrame::OpenPathDone`; `GcOpenWithSafeDir` likewise); a tab of the last session is added without activation as before. Probe row `T1-OPENUNDERQ` |
| MUST-2 | 4 | Maintainer decision 1 (every listed finding fixed here): P7 names the ownership dialog's `config --add`, which round 1 sent to the Inbox (S-1). | Both Git runs of the ownership question's *Trust* (`--get-all safe.directory`, `--add`) run with `GcPumped`. Probe row `P7-OWNERCONFIG`. The Inbox item keeps only P6 (renamed) |
| MUST-3 | 4 | Maintainer decision 3 (a test failing before / passing after): H4 had none (probe C row NOT DRIVEN "time box"); Git resolves a SUBST drive, so the case is buildable. | Probe row `H4-SUBSTFOCUS` in `probe455_f.ps1` (panel at the root of a SUBST drive, the repository folder focused, Ctrl+Shift+G); probe C's row points there |
| SHOULD-1 | 6 | Abort (and Skip) with `submodule.recurse=true` reset a submodule's uncommitted work (replayed: `merge --abort` loses the line); existed before 455, same class as M3. | In scope of D1/D2 (nothing inside a submodule is thrown away by the parent's commands): `-c submodule.recurse=false` before `merge|rebase|cherry-pick|revert --abort|--skip` (replayed: the line is kept); `SalGitStepKindOf` skips a global option's value (`-c k=v`, `-C dir`) so the step is still a merge / rebase (saltests) |
| SHOULD-2 | 3 | Since M1 a follow-up asked over another tab without naming its repository (FR-T1 said: activate first). | Every follow-up question (checkout's stash, diverged pull, rejected push, forced branch delete, Reset's lost paths) is held whole with `WhenNoModal` and then activates its own tab (`ActivateTabById(id, true)`); pull and push questions moved into `GcPullDivergedAsk` / `GcPushRejectedAsk`. FR-T1 amended. Probe row `M1-MODALTAB` now also checks that the question comes after, in its tab |
| SHOULD-3 | 2 | FR-D9 still described the round-1 behaviour. | Amended |
| NOTE-1 | 2 | Partial undo reports success (Discard / Remove without the after tree: staged version not back; Discard of a conflicted file: not unmerged again). | Inbox `git-client-undo-of-a-discard-or-a-reset-during-a-conflict` (severity 2, no data lost) |
| NOTE-2 | 2 | Undo of Reset Hard during a merge restores files, not `MERGE_HEAD`. | Same Inbox item |
| NOTE-3 | 2 | Sub-parts of S6 and P9 (S6-LFSCWD, S6-PIPES, P9-GITDIR, P9-DETECT) have no row failing before. | Accepted, recorded under *Proof* > NOT DRIVEN with the technical reason of each; each finding has other rows that fail before |

Checks after the fixes: `build.cmd` BUILD SUCCEEDED; saltests 647,434 checks, 0 failed; changed
lines formatted with clang-format (`--lines`).

Proof of round 2's fixes - `probe/probe455_f.ps1`, now 8 rows (M1-MODALTAB, T1-OPENUNDERQ,
M2-RESOLVEUNDO, M3-RESETSUB, H4-SUBSTFOCUS in run 1, P7-OWNERCONFIG in run 2):

| Build | FAIL rows | File |
|---|---|---|
| after (final build) | 0 | `probe/result_after_f.txt` |
| round 1's build (`89848640` plug-in) | 3: M1-MODALTAB (A's question over B's), T1-OPENUNDERQ (C took the tab under the question, Discard ran in C), P7-OWNERCONFIG (WM_NULL unanswered during the slow read) | `probe/result_negative_review1_f.txt` |
| before the review (`b87ee95b` plug-in) | 5: the three above + M2-RESOLVEUNDO, M3-RESETSUB | `probe/result_negative_f.txt` |
| before 455 (`e71249a0` plug-in) | 5: M1, T1-OPENUNDERQ, M3, H4-SUBSTFOCUS ("New Tab" page instead of the repository), P7-OWNERCONFIG; M2 passes there (no gate before 455) | `probe/result_negative_pre455_f.txt` |

H4-SUBSTFOCUS passes on both review builds (its fix predates them) and fails on the plug-in
before 455 - its negative control.

Regression on the final build: parts A-E of the 455 probe again - all 0 FAIL (A 18 PASS; B 20 PASS,
2 NOT DRIVEN; C 19 PASS, 2 NOT DRIVEN; D 4 PASS; E 10 PASS, 1 NOT DRIVEN), files
`probe/result_after_review2_a.txt` .. `_e.txt`.

### Round 3 (independent refute-first agent, at `f3e29b76`)

No MUST finding. The reviewer re-ran saltests (647,434 / 0 failed) and probe F on the hidden
desktop (0 FAIL; registry identical by SHA-256 before and after), replayed Abort with
`submodule.recurse=true` (`cherry-pick --abort` loses a dirty submodule's line without the
`-c`, keeps it with it), checked that only Abort / Skip put `-c` first (no other step changes its
kind), and attacked the held-call queue: it is swapped out before it runs, a call queued meanwhile
waits for the next tick, a call that opens a box holds the rest through its own scope,
`DestroyWindow` runs only at `GcModalDepth == 0`, every `ActivateTabById` caller passes
`mustBeActive` inside `WhenNoModal`. The three maintainer decisions are followed.

| Id | Sev | Finding | Done |
|---|---|---|---|
| SHOULD-1 | 3 | A held diverged-pull question with a stash: its run is acknowledged (the job's `After` returned "handled"), so when the question never runs (its tab or the window closed meanwhile) nothing pops the stash and `IDS_E_STASHKEPT` is not shown - the changes are only in the stash. New in round 2; nothing is lost. | Inbox `git-client-a-held-question-dropped-at-a-tab-close-leaves-a` |
| NOTE-1 | 2 | Timer 10 can run held calls between `WM_GC_CLOSEALL` and timer 9's close. | Same Inbox item |
| NOTE-2 | 2 | The force-push answer (and the Merge / Rebase answer) are posted, not held like Pull. | Same Inbox item |
| NOTE-3 | 1 | A close request during the ownership question's `Validate` does not stick (the user had chosen Trust). | Same Inbox item |

A round with only severity 1-3 findings: by the maintainer's rule its findings go to the Inbox and
the run closes (no more fixing). `git status` clean after the review.

## Review round 4 (2026-12-07, after the close; the maintainer's request "review the whole Git Client again and fix what is found")

Six independent reviewers (A threads and lifetime, B data safety, C parsers and output, D security
and processes, E UI and resources, F errors and configuration; brief: refute-first, no edits, git
fixtures under `C:\gcrev2_*`) read the whole plug-in again at `ba2cd4c7`. What survived, and what
was done:

| Id | Sev | Finding | Done |
|---|---|---|---|
| D-F1 | 8 | *Open Safely* bypassed by an include that comes into force after the scan (`includeIf "onbranch:..."`, a target the work tree brings with a checkout): a Switch ran the repository's filters (measured: marker `clean`, `clean`, `smudge`). | An untrusted tab whose findings include an include (`SalGitFindingsInclude`) gets a shared `CGcTrustLive` set; `GcTrustRecheck` scans again before every job step and at the start of every refresh, and `CGcRepoCtx::Make` adds what it found to every later command. Replay of fixture A with the recheck: no marker. saltests `TestGitFindingsInclude455`. |
| C-F1 = B-F1 | 7 | Partial stage / unstage / discard next to "\ No newline at end of file" joined two lines (`b B`, `x y` ...). | `SalGitBuildPartialPatch` emits the marker only after the last line of its side (old / new). Replayed with real `git apply --recount` on 4 fixtures: before 8 joined selections, after none, other results byte-identical. saltests `TestGitPartialNoEol455`. |
| B-F2 | 6 | Discard from the Staged list: `restore` ran before `rm --cached`; `rm --cached` refuses an edited staged new file - the tracked files' changes were already gone, no Undo (a failed job is not journaled). | `rm --cached` runs first; replay: it refuses, nothing changed. |
| F-F1 | 6 | A tab whose `.git` was removed ran every command in the repository above it (often the user profile). | `GIT_CEILING_DIRECTORIES` = the parent of the top level for tab contexts (`SalGitCeilingOf`, saltests `TestGitCeiling455`); job steps append their own environment instead of replacing the context's. Replay: without it `status` listed the outer repository, with it "not a git repository"; intact repository and linked worktree unchanged. |
| F-F2 | 6 | An SSH prompt (unknown host, passphrase without an agent) waited for ever on Git's hidden console. | `SSH_ASKPASS_REQUIRE=force` always; `SSH_ASKPASS` = the user's own (not for background runs) or a program that does not exist: ssh fails at once (measured 0.46 s, "Host key verification failed."). |
| C-F2 | 5 | A diff under 32 MiB with millions of short lines took about 850 MB. | `SALGIT_DIFF_MAX_LINES` (500,000) shown as too large (`SalGitTooManyLines`, saltests `TestGitTooManyLines455`). |
| B-F4 | 5 | Undo decided "the checked-out branch" from the window's last refresh. | `GcUndoEntry` reads `symbolic-ref -q HEAD` itself. |
| A-F2 | 5 | Watcher threads that did not stop in 3 s: `Release` still returned TRUE (DLL unmapped under a thread). | `GcWatchStopAll(force)` returns the result; not forced: the unload is refused. |
| E-F1 | 5 | Sidebar kept focus / selection as row numbers across a refresh: Enter switched to the neighbouring branch (or applied another stash). | `Rebuild` restores them by kind + reference (a stash by its commit). |
| E-F2 | 5 | History rows moved by one when the worktree row appeared / went; a reload clamped the focus onto the worktree row and never found the focused commit. | The shift moves focus and selection; `LoadHistory` starts without a focus and `GcRestoreHistoryFocus` restores focus and selection by commit, quietly. |
| A-F1 | 4 | A held diverged-pull answer refused (tab busy meanwhile) left the stash unannounced. | `GcRunPull` returns whether it started; refused or tab gone: `IDS_E_STASHKEPT` box; the Cancel answer waits in `WhenNoModal` too. |
| B-F3 | 4 | A directory/file conflict (`x/` beside `x~HEAD`): the snapshot refused the folder, so Abort / Skip / Reset Hard were refused. | The folder's files go into the snapshot (a link, a nested repository or more than 10,000 files still refuse). |
| E-F3 | 4 | Sidebar menu kept a reference to its row across the menu loop (a refresh rebuilds `Rows`): Copy name copied another row or read freed memory. | The row is copied. |
| D-F2 | 4 | Trust value FNV-32; a hook compared by size and time only. | Inbox `git-client-trust-value-is-a-32-bit-hash-and-a-hook-is` (changes the stored format). |
| D-F6 | 3 | A hostile commit listing `../x`: Edit at that commit opened a file outside the work tree. | `AbsPathIn` refuses a path that fails `SalGitIsContainedRelPath` (saltests `TestGitContainedPath455`); callers handle "". |
| D-F4 | 3 | The comparator's copies shared one folder per tag (two `README.md` overwrote each other). | A folder per request (`SalGitTempFolderName`, as 455 H3). |
| E-F4 | 3 | Discard on History's "Uncommitted changes" row discarded only the earlier File Status selection. | The row's Discard clears that selection and focus first (all unstaged changes). |
| F-F3 | 3 | Draft / messages written without flush; a draft of 4 MiB or more dropped. | `GcWriteFileExact`; the draft is read up to 256 MiB. |
| D-F7 | 2 | `GIT_ALLOW_PROTOCOL` / `GIT_PROTOCOL_FROM_USER` from the environment won over `protocol.*.allow=never`. | Dropped from the inherited environment. |
| E-F7 | 2 | Touchpad wheel steps lost; the diff window scrolled one line the wrong way with "one screen at a time". | Remainder accumulated; `WHEEL_PAGESCROLL` handled. |
| E-F8 | 1 | Space in a commit's diff showed the untranslated reason "commit". | Space does nothing there. |
| I-1 | 3 | Inbox item `git-client-a-held-question-dropped-at-a-tab-close-leaves-a` (round 3 SHOULD-1, NOTE-1, NOTE-2) and the unload wait. | `ClosingAll` stops held calls at the close; the pull stash of a closed tab is announced; force push and Merge / Rebase answers wait in `WhenNoModal`; the unload waits 3 s, not 10 s. |
| C-F3, D-F3, D-F5, F-F4, E-F5, E-F6, B note | 2-3 | Cut output read as complete; temp copies never removed; lock files after a cancel; ownership dialog result; stale tooltips; commit box cleared. | Inbox `git-client-review-round-4-leftovers-cut-output-temp-copies`. |

### Verification of round 4 (independent refute-first agent, at `7b05b1f0`)

The reviewer re-ran the partial-patch builder against real `git apply --recount [--cached]
[--reverse]` on 16 fixtures (every subset of up to 7 changed lines - 564 selections; final newline
missing on either side, both, EOL-only changes, CRLF, several hunks): all applied and matched an
independent model; the same harness on the builder of `ba2cd4c7` joins lines (negative control).
Ceiling: normal, linked worktree, bare, submodule and `.git` tops discover as before. Discard order,
dropped variables, `SalGitIsContainedRelPath`, the sidebar restore and the close flow sound. Found:

| Id | Sev | Finding | Done |
|---|---|---|---|
| V-F1 | 5 | A diff window reloads at once after a job, before the refresh's recheck (and Undo had none): an include that came into force after a Switch still ran its clean filter there. | `GcTrustRecheck` also at diff load and in the Undo worker. |
| V-F2 | 4 | With the forced, missing askpass ssh sends an *empty password* (up to three per run, every background fetch). | Network commands (`fetch`, `pull`, `push`, `clone`, `ls-remote`, `lfs`, `submodule`, `remote`) run `GIT_SSH_COMMAND=ssh -o BatchMode=yes` unless `GIT_SSH`, `GIT_SSH_COMMAND` or `core.sshCommand` is set (`GcRun` asks `config --get core.sshCommand` first); measured: fails at once, no authentication attempt. |
| V-F3 | 3 | HTTPS failures printed "cannot spawn ...no-ssh-prompts.exe" (Git falls back to `SSH_ASKPASS`). | `CGcResult::Message` drops the lines naming that program. |
| V-F4 | 3 | The recheck repeated the whole trust scan before every step. | First narrowed to `config --local` / `--worktree`; verification 2 F2 showed that misses a submodule's include (a fetch recurses into submodules), so the whole scan stays - only tabs whose scan found an include pay for it. |
| V-F6 | 2 | History details could keep a commit the restored selection no longer has. | `SelectCommits` when the restored selection differs or nothing could be focused. |
| V-F7 | 1-2 | Copy Path copied an empty line for a refused name. | Skipped. |
| V-F5 | 2 | Unload kills a fetch after 3 s: lock files more likely. | With F-F4 in the leftovers item. |

### Verification 2 (independent refute-first agent, at the second batch)

Sound: ssh resolution of `ssh -o BatchMode=yes` (Git for Windows' own OpenSSH, variant ssh, traced
with `GIT_TRACE`), the query's cancel and logging, Undo's own `symbolic-ref`, the snapshot walk
(separators, WTF-8 names, links, nested repositories, deduplication; a long sub-path fails closed),
the pull boxes, the unload refusal, the diff and list changes, the draft writes. Found:

| Id | Sev | Finding | Done |
|---|---|---|---|
| W-F1 | 6 | The second batch's commit carried a standalone MSBuild tree of saltests (127 MB of `.obj` / `.pdb` / `.ilk`). | Not pushed: the commit was amended without them (`c307314c`); `.gitignore` covers `/src/vcxproj/*/tandemcommander/`. |
| W-F2 | 5 | The narrowed recheck (V-F4) no longer read a submodule's configuration, whose include a recursing fetch reads. | The whole scan again (see V-F4). |
| W-F3 | 5 | Undo of a reset / abort that wrote a file `x` where the snapshot's `x/a` was: the index went back, then the files failed (`x` is a file) - half undone, a second Undo refused. | Before anything changes, a file in place of a snapshot file's folder is checked: written by the operation and untouched since (in `FilesAfter`, which now also records the paths' parents - folders are skipped, a file in a folder's place is kept) = removed before the files come back; otherwise the Undo is refused. Not driven by a probe (code review in the final verification). |
| W-F4 | 4 | Batch mode shut out the user's own `SSH_ASKPASS` program in the foreground. | No batch mode for a foreground run when the user has `SSH_ASKPASS`. |
| W-F5 | 3 | A History reload cut a multi-selection to the first streamed batch (a two-commit compare became one commit). | The selection is completed and checked only when the load ends. |
| W-F6 | 2 | The ssh query of a clone read a repository around the target folder; a failed query skipped batch mode. | A clone asks `--global` and `--system`; any query that does not return a value counts as not chosen. |
| W-F7 | 2 | Comparator copies pile up in `%TEMP%`. | Part 2 of the leftovers item. |

### Verification 3 (independent refute-first agent, at `c846fd88`)

Sound, measured with real git 2.51.1: `reset --hard` to a commit with a file `x` over an untracked
`x/a` records `x` in `FilesAfter` and the Undo goes back without a half state; abort / skip are not
journaled (no Undo path); the discard / remove "created file goes away" loop can only meet a parent
the operation created; a normal Undo is never newly refused; the journal is in memory only (no old
entries). The askpass test matches `GcEnvironment`; the recheck has no re-entrancy; every History
restore is guarded by the active tab. Found:

| Id | Sev | Finding | Done |
|---|---|---|---|
| X-F1 | 4 | A clone's `--global` / `--system` query reads no includes: a `core.sshCommand` from an included file read as unset and batch mode replaced the user's command (measured: `plink-from-include` replaced by `ssh -o BatchMode=yes`). | `--includes`; any `includeIf` of the global or system configuration counts as a choice (measured: the query lists `includeif.gitdir:...path`). |
| X-F2 | 3 | At the end of a reload the selection rebuilt from commits dropped a selected worktree row while the focus stayed on it. | Rebuilt only when the focus is on the focused commit; a selected worktree row stays. |
| X-F3 | 3 | A focused commit outside the first streamed batch: the restore fell back to HEAD (selecting it) and lost the selection. | While streaming, nothing is focused until the commit comes; HEAD only when the load ends. |

### Final verification (independent refute-first agent, at `ff6e44bd`)

The clone query measured with real git 2.51.1: a missing global or system file, no includes and no
`sshCommand` = batch mode (exit 1 everywhere); `--includes` follows a relative `include.path` and
`~/.config/git/config`; the regex matches canonical `includeif.*` names and not `include.path`; a
cancelled query skips batch mode. Every History load ends with the final restore (errors and a new
load included); a stale focused commit falls back to HEAD. Found only severity 2-3 History
selection edges around the worktree row (`SelOids` never records it) and a Ctrl-moved focus during
the load: by the rule for a round with only severity 1-3 findings, part 7 of the Inbox item
`git-client-review-round-4-leftovers-cut-output-temp-copies`; the round ends here.

The 455 probes a-f on `7b05b1f0`, `c846fd88` and `ff6e44bd`: 0 FAIL each time (one run of probe B on
the second batch failed only because its screenshot folder was removed while it ran), registry
identical before and after every run.

Commits: `8d697196`, `92f45934`, `7b05b1f0`, `c307314c`, `c846fd88`, `ff6e44bd` and the docs commit.
