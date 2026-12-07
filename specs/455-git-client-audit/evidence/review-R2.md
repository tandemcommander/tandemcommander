# R2 data safety - report essentials (fixtures C:\gcrev_data\, harness/fuzzer C:\gcrev_data\h\)

F1 sev7 CONFIRMED: Discard on a submodule item (gccommands.cpp:2607-2708 CM_DISCARD; toolbar discard-all too) runs git restore --worktree <sub>; with submodule.recurse=true git force-checks out submodule -> uncommitted edits inside destroyed, HEAD moved; GcMakeSnapshot (gcops.cpp:87-96) skips folders with .git so no snapshot, while question promises Undo. Without recurse: silently nothing.
Fix: exclude submodule items (f.Submodule) from Discard/discard-all with info message; add --no-recurse-submodules to every restore step. Test: fixture parent+submodule lib, recurse=true, lib/l.txt unchanged.

F2 sev6 CONFIRMED: Remove (gccommands.cpp:2710-2729 CM_REMOVE, git rm -r -f) on submodule deletes its work tree incl. untracked, no snapshot, no recycle. Fix: refuse for submodule entries (or no -f).

F3 sev6 CONFIRMED: Hard reset: GcPathsLostByReset (gcops.cpp:338-363) takes only untracked paths equal to a target path; reset --hard also deletes untracked folders where target has a file (foo/bar when target has file foo) and untracked files where target has folder (file dir when target has dir/file). No question, no snapshot. CM_RESET gccommands.cpp:2321-2348.
Fix: also take untracked path when a parent folder is a target path or when it is a parent folder of a target path; snapshot must hold folder contents (GcMakeSnapshot refuses folder in file's place). Possibly same gap for rebase/merge --abort.

F4 sev6 CONFIRMED (fuzzer): Context lines = 0 (gcdialogs.cpp:1442 allows DiffContext 0; gcconfig.cpp:235; gcdiffwnd.cpp:167; apply --recount at gcdiffwnd.cpp:755 without --unidiff-zero): hunk/line stage/unstage/discard misplace lines (16/257 wrong, 108 fail); zero-count side header off by one. Context 1/3: 385 correct.
Fix: Refusal() 'context' when Context==0, or always load the patch diff with >= -U1. Test: saltests/fuzzer CTXS=0 zero mismatches.

F5 sev5 CONFIRMED: Undo of index op (gcops.cpp:1013-1014 indexBack = git read-tree <IndexBefore>) in sparse checkout clears skip-worktree (and intent-to-add, assume-unchanged) -> out-of-cone paths show deleted; later Stage All/commit -a commits deletions. State.Sparse detected but unused.
Fix: restore only touched paths: git restore --staged --source=<IndexBefore> --pathspec-from-file (paths from diff-tree -r --name-only IndexBefore IndexAfter); or refuse Undo when sparse.

F6 sev4 CONFIRMED: Discard on intent-to-add file (git add -N; gcframe.cpp:1087-1093 '.A' -> unstaged item Status 'A'; gccommands.cpp:2626-2678) -> restore --worktree writes empty blob, file 0 bytes; discard-all too. Fix: treat Work=='A' like untracked: Recycle Bin + rm --cached.

F7 sev4 CONFIRMED: partial Unstage of staged rename reverses whole rename (salgitpatch.h:545-551 copies rename from/to header; gcdiffwnd.cpp:755-759). Fix: SalGitPartialRefusal refuses rename/copy diffs (or build vs new path). saltests.

F8 sev3: Undo of stage/unstage during conflict: IndexBefore = GcWriteIndexTree "" (gcops.cpp:495) -> indexBack returns success, journal ok, nothing undone (gcops.cpp:1013-1018). Fix: GcCanUndo false for index ops with empty IndexBefore.

F9 sev2: Undo of checkout gcops.cpp:1072 checkout --end-of-options <oldBranch> without trailing -- -> path if branch deleted and file named so exists. Fix: add -- or switch.

Sound: patch builder ctx 1/3, CRLF autocrlf, refusals, whole-file discard snapshot/recycle, undo of discard bytes, snapshot pruning, stash by oid, branch -d/-D, force-with-lease + force-if-includes, amend warning, no git clean, pull autostash, cancellation only network (GIT_OPTIONAL_LOCKS=0).
Not checked: rebase/merge --abort untracked in the way; stale locks after cancelled fetch; apply --recount with repeated blocks.
