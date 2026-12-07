# R7 operations end to end - report essentials (fixtures C:\gcrev_ops\)

F1 sev6 CONFIRMED: Unstage All (gccommands.cpp:2593-2605 CM_UNSTAGEALL, also CM_B_UNSTAGEALL_S; enabled gcchrome.cpp:536 during op) runs `git reset -q` which deletes MERGE_HEAD/CHERRY_PICK_HEAD -> merge state lost, conflict markers file plain modified, next commit single parent; Undo cannot restore (index snapshot empty with conflicts).
Fix: restore --staged <all staged paths> via GcPathStep, or `reset -q -- .` (keeps op state); keep rm --cached for unborn branch. Test: merge conflict -> Unstage All -> MERGE_HEAD exists, Continue offered.

F2 sev5 CONFIRMED: multi-commit cherry-pick queue (.git/sequencer) - GcReadRepoState (gcgit.cpp:343-349) checks only CHERRY_PICK_HEAD/REVERT_HEAD; Commit (CommitNow gccommands.cpp:300-381) after resolving a conflict removes CHERRY_PICK_HEAD but queue stays -> plug-in shows nothing in progress, Continue/Abort disabled, remaining picks never applied, later multi-pick fails "cherry-pick is already in progress".
Fix: sequencer/todo existing => cherry-pick/revert in progress (first word of line); CommitNow with .git/sequencer -> commit then cherry-pick --continue.

F3 sev5 CONFIRMED: GcPullDialog (gcdialogs.cpp:890-894) always names branch by short name -> pull/fetch origin rel (gccommands.cpp:799-809, SalGitPullStepA); remote with tag rel -> fetches tag, "Already up to date" exit 0 (or merges tag).
Fix: if chosen branch == upstream on upstream remote -> leave empty (plain git pull <remote>); else refs/heads/<name>; SalGitPullPlan accepts refs/heads/ names. saltests row.

F4 sev4 CONFIRMED: upstream local branch (branch.<b>.remote = .) - GcDefaultRemote (gccommands.cpp:58-71, 1828) falls back to origin, pull origin without branch fails; dialog (gcdialogs.cpp:871) can't pick '.'.
Fix: configured remote '.' (or not in list) -> plain git pull (no remote) or '.' + merge ref.

F5 sev4: Push dialog defaults (gccommands.cpp:1847-1850, 1871; gcdialogs.cpp:813): remote branch = local name (dev tracking origin/develop pushes dev:dev, creates new branch); remote = upstream's remote ignoring pushRemote/remote.pushDefault. Fix: defaults from SalGitPushDest(branch, lr->Push, lr->PushRemote...), fallback upstream branch name on upstream remote.

F6 sev3 CONFIRMED: empty-message commit of concluded merge (gccommands.cpp:365-366 CommitNow, 2860-2861 CM_CONTINUE merge) `commit --no-edit` keeps "# Conflicts:" lines. Fix: --cleanup=strip with --no-edit (MERGE_MSG) or merge --continue with GIT_EDITOR=true.

F7 sev3 CONFIRMED: annotated tag (gccommands.cpp:2094 CM_TAG) `tag -a -F -` strips '#' lines ("#42 release" lost). Fix: --cleanup=whitespace.

F8 sev3: Delete remote branch (gccommands.cpp:2279-2295) maps refs/remotes/<remote>/<rest> -> :refs/heads/<rest> assuming default fetch refspec; custom refspec deletes a different remote branch. Fix: reverse-map via remote.<r>.fetch (pure rule + saltests), refuse when not mappable.

F9 sev2 CONFIRMED: Track remote branch (gccommands.cpp:1998) short name ambiguous if local branch origin/feature -> use --set-upstream-to=refs/remotes/...

F10 sev2: rebase on detached HEAD silent (gccommands.cpp:2048-2051, enabled gcchrome.cpp:509-511) [=R5 F4]; quick pull with upstream deleted: vaguer error than git (gccommands.cpp:919-922); stash with only untracked & include-untracked off -> "No local changes to save" exit 0 shown as success (gccommands.cpp:2109-2125).

Sound: --end-of-options everywhere accepted, fully qualified push refspecs/lease, switch --no-guess, fetch --prune --tags, commit -F - keeps #, stash pop collision, branch delete, LC_ALL=C, GIT_EDITOR=true, cherry-pick -m 1, revert merge -m, reset modes, clone args, unborn branch, pull plan.
