// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// git451_tests.inc - feature 451 (the Git Client's progress window): saltests of the pure rules
// in src/common/salgitprogress.h. Included by saltests.cpp after git449_tests.inc.

#include "salgitprogress.h"
#include "salsvgpixels.h"

static void TestGitProgressClassify451()
{
    CSalGitProgressLine p = SalGitProgressClassify("Receiving objects:  45% (450/1000), 1.20 MiB | 2.00 MiB/s");
    CHECK(p.IsProgress && !p.Server && p.Phase == sgphReceiving && p.Percent == 45 && p.Done == 450 && p.Total == 1000);
    CHECK(p.Amount == "1.20 MiB" && p.Rate == "2.00 MiB/s" && !p.Finished && p.Name == "Receiving objects");
    p = SalGitProgressClassify("Receiving objects: 100% (1503/1503), 2.87 MiB | 193.00 KiB/s, done.");
    CHECK(p.IsProgress && p.Percent == 100 && p.Finished && p.Amount == "2.87 MiB" && p.Rate == "193.00 KiB/s");
    p = SalGitProgressClassify("remote: Counting objects:  38% (572/1503)        ");
    CHECK(p.IsProgress && p.Server && p.Phase == sgphCounting && p.Percent == 38 && p.Done == 572 && p.Total == 1503);
    p = SalGitProgressClassify("remote: Enumerating objects: 1503, done.");
    CHECK(p.IsProgress && p.Server && p.Phase == sgphEnumerating && p.Percent == -1 && p.Done == 1503 && p.Total == -1 && p.Finished);
    p = SalGitProgressClassify("Enumerating objects: 5, done.");
    CHECK(p.IsProgress && !p.Server && p.Phase == sgphEnumerating && p.Done == 5);
    p = SalGitProgressClassify("Writing objects:  50% (2/4), 300 bytes | 300.00 KiB/s");
    CHECK(p.IsProgress && p.Phase == sgphWriting && p.Percent == 50 && p.Amount == "300 bytes");
    p = SalGitProgressClassify("Resolving deltas: 100% (1/1), completed with 1 local object.");
    CHECK(p.IsProgress && p.Phase == sgphResolving && p.Finished);
    p = SalGitProgressClassify("Updating files:  45% (450/1000)");
    CHECK(p.IsProgress && p.Phase == sgphUpdating && p.Percent == 45);
    p = SalGitProgressClassify("Downloading LFS objects:  45% (9/20), 1.2 MB | 300 KB/s");
    CHECK(p.IsProgress && p.Phase == sgphLfsDownload && p.Done == 9 && p.Total == 20 && p.Rate == "300 KB/s");
    p = SalGitProgressClassify("Uploading LFS objects: 100% (1/1), 10 B | 0 B/s, done.");
    CHECK(p.IsProgress && p.Phase == sgphLfsUpload && p.Finished);
    p = SalGitProgressClassify("Rebasing (3/12)");
    CHECK(p.IsProgress && p.Phase == sgphRebasing && p.Done == 3 && p.Total == 12 && p.Percent == 25);
    p = SalGitProgressClassify("Checking connectivity: 1503, done.");
    CHECK(p.IsProgress && p.Phase == sgphChecking);
    p = SalGitProgressClassify("Refresh index: 100% (3/3), done.");
    CHECK(p.IsProgress && p.Phase == sgphRefreshing);
    p = SalGitProgressClassify("Packing frobs:  10% (1/10)"); // a phase this table does not name
    CHECK(p.IsProgress && p.Phase == sgphUnknown && p.Name == "Packing frobs");
    // output, never a phase (D6)
    CHECK(!SalGitProgressClassify("hint: You have divergent branches and need to specify how to reconcile them.").IsProgress);
    CHECK(!SalGitProgressClassify("warning: 5 files were left").IsProgress);
    CHECK(!SalGitProgressClassify("error: failed to push some refs to 'x'").IsProgress);
    CHECK(!SalGitProgressClassify("fatal: Authentication failed for 'https://x/'").IsProgress);
    CHECK(!SalGitProgressClassify("CONFLICT (content): Merge conflict in a.txt").IsProgress);
    CHECK(!SalGitProgressClassify("Auto-merging a.txt").IsProgress);
    CHECK(!SalGitProgressClassify("Cloning into 'x'...").IsProgress);
    CHECK(!SalGitProgressClassify("remote: Total 1503 (delta 0), reused 0 (delta 0), pack-reused 0").IsProgress);
    CHECK(!SalGitProgressClassify("remote: Create a pull request for 'x' on GitHub by visiting:").IsProgress);
    CHECK(!SalGitProgressClassify("Note: switching to 'abc'.").IsProgress);       // a sentence after the colon
    CHECK(!SalGitProgressClassify("Updating files: 12 files were updated").IsProgress); // a number, then words
    CHECK(!SalGitProgressClassify("Rebasing (3/x)").IsProgress);
    CHECK(!SalGitProgressClassify("").IsProgress);
    CHECK(!SalGitProgressClassify("remote: ").IsProgress);
    CHECK(SalGitProgressClassify("Receiving objects: 250% (5/2)").Percent == 100); // clamped
}

static void TestGitOutputBuffer451()
{
    CSalGitOutputBuffer b(4);
    b.AddCommand("> git fetch --progress origin");
    b.Add("remote: Counting objects:  10% (1/10)", true, true);
    b.Add("remote: Counting objects:  50% (5/10)", true, true); // replaces the line
    b.Add("remote: Counting objects: 100% (10/10), done.", false, true);
    CHECK(b.Get().size() == 2 && b.Get()[1] == "remote: Counting objects: 100% (10/10), done." && !b.HasMessage);
    b.Add("remote: Total 10 (delta 0), reused 0 (delta 0)", false, true);
    CHECK(!b.HasMessage);
    b.Add("remote: Create a pull request for 'x' on GitHub by visiting:", false, true);
    CHECK(b.HasMessage && b.FirstMessageIndex() == 3);
    b.Add("From https://user:secret@example.invalid/r", false, true);
    CHECK(b.Get().size() == 4); // the oldest line dropped
    CHECK(b.Get()[3].find("secret") == std::string::npos && b.Get()[3].find("***") != std::string::npos);
    CHECK(b.FirstMessageIndex() == 2);
    b.Add("x", false, false);
    b.Add("y", false, false);
    b.Add("z", false, false);
    CHECK(b.FirstMessageIndex() == -1 && b.HasMessage); // its line scrolled out of the buffer
    CHECK(b.Text() == "From https://***@example.invalid/r\r\nx\r\ny\r\nz"); // (455 S5: the whole user-info)
    // hints and warnings are messages; a commit's stderr (hooks) too, when the step says so
    CSalGitOutputBuffer c;
    c.Add("hint: Updates were rejected", false, true);
    CHECK(c.HasMessage);
    CSalGitOutputBuffer d;
    d.Add("lint: 3 files checked", false, true);
    CHECK(!d.HasMessage);
    d.Add("lint: 3 files checked", false, true, true);
    CHECK(d.HasMessage);
    CSalGitOutputBuffer e;
    e.Add("[main 1a2b3c4] Fix", false, false, true); // stdout is never a message by itself
    CHECK(!e.HasMessage);
    // a '\r' line followed by a command line: the command starts a new line
    CSalGitOutputBuffer f;
    f.Add("Receiving objects:  5% (1/20)", true, true);
    f.AddCommand("> git merge");
    f.Add("Updating a..b", false, false);
    CHECK(f.Get().size() == 3 && f.Get()[1] == "> git merge");
    // CR LF line ends (a hook on Windows): each line stays; LF LF keeps an empty line
    CSalGitOutputBuffer g;
    g.Add("one", true, true);
    g.Add("", false, true);
    g.Add("two", true, true);
    g.Add("", false, true);
    g.Add("", false, true);
    g.Add("three", false, true);
    CHECK(g.Get().size() == 4 && g.Get()[0] == "one" && g.Get()[1] == "two" && g.Get()[2].empty() && g.Get()[3] == "three");
    g.Add("", true, true); // a bare CR
    CHECK(g.Get().size() == 4);
    // review 451: a stderr line left open by '\r' is not replaced by a stdout line
    CSalGitOutputBuffer h;
    h.Add("hook: checking", true, true);
    h.Add("[main 1a2b3c4] Fix", false, false);
    h.Add("", false, true); // the hook's '\n' after its '\r'
    CHECK(h.Get().size() == 2 && h.Get()[0] == "hook: checking" && h.Get()[1] == "[main 1a2b3c4] Fix");
}

static void TestGitElapsedAndTiming451()
{
    CHECK(SalGitFormatElapsed(0) == "0:00");
    CHECK(SalGitFormatElapsed(7999) == "0:07");
    CHECK(SalGitFormatElapsed(750000) == "12:30");
    CHECK(SalGitFormatElapsed(3723000) == "1:02:03");

    // 461 (contracts/progress-window-461.md C1, C3): the window from 0.3 s, its end by the outcome only
    CSalGitWindowInputs in;
    in.Start = 10000;
    in.Now = 10299;
    CHECK(!SalGitWindowWanted(in)); // not before 0.3 s
    in.Now = 10300;
    CHECK(SalGitWindowWanted(in));
    in.TabActive = false;
    CHECK(!SalGitWindowWanted(in)); // the window belongs to its tab
    in.TabActive = true;
    in.State = sgrsStopping;
    CHECK(SalGitWindowWanted(in)); // Stopping keeps it
    in.State = sgrsRunning;
    in.Now = 5000; // a clock before the start (never wraps into "long ago")
    CHECK(!SalGitWindowWanted(in) && SalGitStripWanted(in) == sgskNone);
    // strip: running after 0.3 s, with the window (503: was 0.4 s)
    in.Now = 10299;
    CHECK(SalGitStripWanted(in) == sgskNone);
    in.Now = 10300;
    CHECK(SalGitStripWanted(in) == sgskRunning);
    // a clean success: not kept, nothing at all (FR-004)
    CSalGitWindowInputs q;
    q.Start = 1000;
    q.End = q.Now = 1200;
    q.State = sgrsSucceeded;
    CHECK(!SalGitWindowWanted(q) && SalGitStripWanted(q) == sgskNone);
    q.End = q.Now = 60000; // also after a long run: the strip has no success band any more
    CHECK(!SalGitWindowWanted(q) && SalGitStripWanted(q) == sgskNone);
    // a kept success: until closed, whatever the time
    q.Kept = true;
    q.Now = 10000000;
    CHECK(SalGitWindowWanted(q) && SalGitStripWanted(q) == sgskNone);
    q.Acknowledged = true;
    CHECK(!SalGitWindowWanted(q));
    q.Acknowledged = false;
    q.TabActive = false;
    CHECK(!SalGitWindowWanted(q)); // on its tab only (shown again on return, FR-015)
    // a cancel: kept (FR-009), the window says it - no band
    CSalGitWindowInputs c;
    c.Start = 0;
    c.End = 500;
    c.Now = 9000000;
    c.State = sgrsCancelled;
    CHECK(SalGitWindowWanted(c) && SalGitStripWanted(c) == sgskNone);
    c.Acknowledged = true;
    CHECK(!SalGitWindowWanted(c));
    // a failure: the error view at once, also after a quick run and whoever is in front (R9)
    CSalGitWindowInputs f;
    f.Start = 0;
    f.End = f.Now = 50;
    f.State = sgrsFailed;
    CHECK(SalGitWindowWanted(f) && SalGitStripWanted(f) == sgskFailed);
    f.TabActive = false;
    CHECK(!SalGitWindowWanted(f) && SalGitStripWanted(f) == sgskFailed); // the window on its tab only
    f.TabActive = true;
    f.Acknowledged = true;
    CHECK(!SalGitWindowWanted(f) && SalGitStripWanted(f) == sgskNone);
    // SalGitSuccessKept: the four inputs, every combination (C3)
    for (int m = 0; m < 16; m++)
    {
        bool autoClose = (m & 1) != 0, asked = (m & 2) != 0, msg = (m & 4) != 0, ranLong = (m & 8) != 0;
        bool expect = asked || msg || (!autoClose && ranLong);
        CHECK(SalGitSuccessKept(autoClose, asked, msg, ranLong) == expect);
    }
    CHECK(!SalGitSuccessKept(true, false, false, true));   // the default: a clean success closes
    CHECK(SalGitSuccessKept(false, false, false, true));   // the option off keeps a shown run
    CHECK(!SalGitSuccessKept(false, false, false, false)); // ... not a run under 0.3 s (plan R2)
    CHECK(SalGitSuccessKept(true, true, false, false));    // a question keeps it (FR-007)
    CHECK(SalGitSuccessKept(true, false, true, false));    // a message keeps it (FR-008)
    CHECK(!SalGitRanLong(1000, 1299) && SalGitRanLong(1000, 1300) && !SalGitRanLong(1000, 900));
    // SalGitRunLocks (FR-018, FR-021)
    CHECK(SalGitRunLocks(true, false, false));   // busy (also before the run exists)
    CHECK(SalGitRunLocks(false, true, false));   // a result not closed yet
    CHECK(!SalGitRunLocks(false, true, true));   // closed (or auto-closed)
    CHECK(!SalGitRunLocks(false, false, false)); // nothing
    CHECK(SalGitRunLocks(true, true, true));     // a new operation started
    // SalGitVeilWanted (FR-002, FR-019): the lock at once, the veil from 0.3 s
    CHECK(!SalGitVeilWanted(true, true, false, false, false, 1299, 1000));
    CHECK(SalGitVeilWanted(true, true, false, false, false, 1300, 1000));
    CHECK(SalGitVeilWanted(true, true, false, true, false, 1010, 1000));   // an ended kept result: at once
    CHECK(SalGitVeilWanted(true, true, false, false, true, 1010, 1000));   // a held run's question
    CHECK(!SalGitVeilWanted(false, true, false, true, false, 9000, 1000)); // not locked
    CHECK(!SalGitVeilWanted(true, false, false, true, false, 9000, 1000)); // another tab is active
    CHECK(!SalGitVeilWanted(true, true, true, true, false, 9000, 1000));   // minimised
    CHECK(!SalGitVeilWanted(true, true, false, false, false, 500, 1000));  // a clock before the start
    // SalGitDoneNoteWanted (FR-025): 4 s after the auto-close, on its tab
    CHECK(SalGitDoneNoteWanted(true, true, 5000, 5000));
    CHECK(SalGitDoneNoteWanted(true, true, 8999, 5000));
    CHECK(!SalGitDoneNoteWanted(true, true, 9000, 5000));
    CHECK(!SalGitDoneNoteWanted(false, true, 5000, 5000)); // kept or not a success: no note
    CHECK(!SalGitDoneNoteWanted(true, false, 5000, 5000)); // another tab
    CHECK(!SalGitDoneNoteWanted(true, true, 4000, 5000));  // a clock before the end
    // silence
    CHECK(SalGitSilence(20000, 5000, sgrsRunning) == 15000);
    CHECK(SalGitSilence(19999, 5000, sgrsRunning) == 0);
    CHECK(SalGitSilence(30000, 5000, sgrsStopping) == 0);
    CHECK(SalGitSilence(30000, 0, sgrsRunning) == 0);
}

static void TestGitStepKinds451()
{
    CHECK(SalGitStepKindOf({"stash", "push", "-m", "Tandem Commander: before pull #1"}) == sgstStashPush);
    CHECK(SalGitStepKindOf({"stash", "pop", "stash@{0}"}) == sgstStashPop);
    CHECK(SalGitStepKindOf({"stash", "apply", "--index", "stash@{1}"}) == sgstStashPop);
    CHECK(SalGitStepKindOf({"stash", "drop", "stash@{1}"}) == sgstOther);
    CHECK(SalGitStepKindOf({"fetch", "--progress", "--end-of-options", "origin"}) == sgstFetch);
    CHECK(SalGitStepKindOf({"pull", "--progress", "--rebase"}) == sgstPull);
    CHECK(SalGitStepKindOf({"push", "--progress", "--end-of-options", "origin", "main"}) == sgstPush);
    CHECK(SalGitStepKindOf({"commit", "-F", "-"}) == sgstCommit);
    CHECK(SalGitStepKindOf({"switch", "--progress", "dev"}) == sgstCheckout);
    CHECK(SalGitStepKindOf({"lfs", "fetch", "--all"}) == sgstLfsFetch);
    CHECK(SalGitStepKindOf({"lfs", "pull"}) == sgstLfsPull);
    CHECK(SalGitStepKindOf({"lfs", "push", "origin", "main"}) == sgstLfsPush);
    CHECK(SalGitStepKindOf({"lfs", "track", "*.bin"}) == sgstLfsOther);
    CHECK(SalGitStepKindOf({"submodule", "update", "--init", "--recursive"}) == sgstSubmoduleUpdate);
    CHECK(SalGitStepKindOf({}) == sgstOther);
    CHECK(SalGitStepKindOf({"--no-pager"}) == sgstOther);
    // cancellable: only the steps that talk to a remote; never a local write, never one "git pull" (D3, FR-017)
    CHECK(SalGitStepIsNetwork(sgstFetch) && SalGitStepIsNetwork(sgstPush) && SalGitStepIsNetwork(sgstClone));
    CHECK(!SalGitStepIsNetwork(sgstLfsPull) && SalGitStepIsNetwork(sgstLfsFetch) && SalGitStepIsNetwork(sgstSubmoduleUpdate));
    CHECK(!SalGitStepIsNetwork(sgstPull) && !SalGitStepIsNetwork(sgstStashPush) && !SalGitStepIsNetwork(sgstStashPop));
    CHECK(!SalGitStepIsNetwork(sgstCommit) && !SalGitStepIsNetwork(sgstMerge) && !SalGitStepIsNetwork(sgstOther));
    CHECK(SalGitStepHooks(sgstCommit).size() == 4 && std::string(SalGitStepHooks(sgstPush)[0]) == "pre-push");
    CHECK(SalGitStepHooks(sgstFetch).empty());
}

// 'git config -z --list' output of "key\nvalue" entries
static std::string GitConfigList451(std::initializer_list<const char*> entries)
{
    std::string z;
    for (const char* e : entries)
    {
        z += e;
        z += '\0';
    }
    return z;
}

static std::string GitArgs451(const std::vector<std::string>& a)
{
    std::string s;
    for (const std::string& x : a)
        s += (s.empty() ? "" : " ") + x;
    return s;
}

static void TestGitPullPlan451()
{
    // the configuration list: sections lowercased by Git, a subsection keeps its case
    CSalGitPullConfig c = SalGitPullConfigFromList(
        GitConfigList451({"pull.rebase\nfalse", "branch.Main.rebase\ntrue", "branch.Main.merge\nrefs/heads/main", "branch.Main.remote\norigin",
                          "branch.main.rebase\nmerges", "pull.ff\nonly", "pull.autostash\ntrue", "rebase.autostash\nfalse",
                          "remote.origin.fetch\n+refs/heads/*:refs/remotes/origin/*", "remote.Up.fetch\n+refs/heads/*:refs/heads/*",
                          "submodule.recurse", "pull.rebase\ntrue"}),
        "Main");
    CHECK(c.PullRebase == "true" && c.BranchRebase == "true" && c.PullFf == "only" && c.BranchRemote == "origin");
    CHECK(c.MergeRefs.size() == 1 && c.MergeRefs[0] == "refs/heads/main" && c.SubmoduleRecurse == "true");
    CHECK(c.PullAutoStash == "true" && c.RebaseAutoStash == "false");
    CHECK(c.RemoteFetch.size() == 2 && c.RemoteFetch[0].first == "origin" && c.RemoteFetch[1].first == "Up");
    CHECK(SalGitConfigBool("Yes") == 1 && SalGitConfigBool("off") == 0 && SalGitConfigBool("merges") == -1);

    // the base: main tracks origin/main, nothing configured (research/pull-two-step.md §1)
    CSalGitPullConfig b;
    b.Branch = "main";
    b.MergeRefs = {"refs/heads/main"};
    b.BranchRemote = "origin";
    b.Upstream = "refs/remotes/origin/main";
    b.RemoteFetch = {{"origin", "+refs/heads/*:refs/remotes/origin/*"}};
    // the plug-in's "unset" mode: --ff-only (the question Merge / Rebase follows a divergence)
    CSalGitPullPlan p = SalGitPullPlan(b, sgpaFfOnly, "origin", "main");
    CHECK(p.TwoSteps && !p.RebasePath && p.FfOnly && p.MergeFf == "--ff-only" && p.AsMerge.empty() && p.ForkRef.empty());
    CHECK(GitArgs451(SalGitPullStepA(p)) == "fetch --update-head-ok --progress --end-of-options origin main");
    CHECK(GitArgs451(SalGitPullStepB(p, "M", true, "", false)) == "merge --progress --no-edit --ff-only FETCH_HEAD");
    CHECK(GitArgs451(SalGitPullStepB(p, "M", false, "", false)) == "merge --progress --no-edit --ff-only FETCH_HEAD"); // fails as the pull
    // Merge (--no-rebase)
    p = SalGitPullPlan(b, sgpaMerge, "origin", "main");
    CHECK(p.TwoSteps && !p.RebasePath && !p.FfOnly && p.MergeFf.empty());
    CHECK(GitArgs451(SalGitPullStepB(p, "M", false, "", false)) == "merge --progress --no-edit FETCH_HEAD");
    // Rebase (--rebase): the fork point of the remote-tracking ref, read before the fetch
    p = SalGitPullPlan(b, sgpaRebase, "origin", "main");
    CHECK(p.TwoSteps && p.RebasePath && p.RebaseKind.empty() && p.AsRebase == "--no-autostash" && p.ForkRef == "refs/remotes/origin/main");
    CHECK(GitArgs451(SalGitPullStepB(p, "M", false, "", false)) == "rebase --no-autostash --onto M M");
    CHECK(GitArgs451(SalGitPullStepB(p, "M", false, "FP", false)) == "rebase --no-autostash --onto M FP"); // force-pushed upstream
    CHECK(GitArgs451(SalGitPullStepB(p, "M", false, "FP", true)) == "rebase --no-autostash --onto M M");
    CHECK(GitArgs451(SalGitPullStepB(p, "M", true, "FP", false)) == "merge --progress --no-edit --ff-only --no-autostash FETCH_HEAD"); // a fast-forward
    // without an explicit branch: the upstream's full name (a custom refspec maps it)
    b.Upstream = "refs/remotes/origin/mymain";
    p = SalGitPullPlan(b, sgpaRebase, "", "");
    CHECK(p.TwoSteps && p.ForkRef == "refs/remotes/origin/mymain" && p.FetchRemote == "origin" && p.FetchBranch.empty());
    CHECK(GitArgs451(SalGitPullStepA(p)) == "fetch --update-head-ok --progress --end-of-options origin");
    p = SalGitPullPlan(b, sgpaRebase, "origin", "main");
    CHECK(p.ForkRef == "refs/remotes/origin/main"); // pull's literal formula with a branch given
    b.Upstream = "refs/remotes/origin/main";

    // the configuration decides (no flag)
    CSalGitPullConfig s = b;
    p = SalGitPullPlan(s, sgpaConfig, "origin", "main");
    CHECK(!p.TwoSteps && p.Why == "pull.rebase"); // nothing set: Git asks itself
    s.PullFf = "only";
    p = SalGitPullPlan(s, sgpaConfig, "origin", "main");
    CHECK(p.TwoSteps && p.FfOnly && p.MergeFf == "--ff-only");
    p = SalGitPullPlan(s, sgpaMerge, "origin", "main"); // --no-rebase overrides only: a merge commit
    CHECK(p.TwoSteps && !p.FfOnly && p.MergeFf == "--ff");
    p = SalGitPullPlan(s, sgpaRebase, "origin", "main"); // --rebase overrides pull.ff=only
    CHECK(p.TwoSteps && p.RebasePath && !p.FfOnly);
    s.PullRebase = "true"; // pull.rebase=true + pull.ff=only, no flag: a fast-forward only
    p = SalGitPullPlan(s, sgpaConfig, "origin", "main");
    CHECK(p.TwoSteps && p.RebasePath && p.FfOnly);
    CHECK(GitArgs451(SalGitPullStepB(p, "M", false, "", false)) == "merge --progress --no-edit --ff-only --no-autostash FETCH_HEAD");
    s = b;
    s.PullFf = "false";
    CHECK(SalGitPullPlan(s, sgpaConfig, "origin", "main").MergeFf == "--no-ff");
    s.PullFf = "true";
    CHECK(SalGitPullPlan(s, sgpaMerge, "origin", "main").MergeFf == "--ff");
    s = b;
    s.PullRebase = "true";
    s.BranchRebase = "false"; // branch.<name>.rebase over pull.rebase
    p = SalGitPullPlan(s, sgpaConfig, "origin", "main");
    CHECK(p.TwoSteps && !p.RebasePath);
    s.BranchRebase = "merges";
    p = SalGitPullPlan(s, sgpaConfig, "origin", "main");
    CHECK(p.TwoSteps && p.RebasePath && p.RebaseKind == "--rebase-merges");
    CHECK(GitArgs451(SalGitPullStepB(p, "M", false, "", false)) == "rebase --rebase-merges --no-autostash --onto M M");
    CHECK(SalGitPullPlan(s, sgpaRebase, "origin", "main").RebaseKind.empty()); // --rebase: a plain rebase
    s.BranchRebase = "interactive";
    p = SalGitPullPlan(s, sgpaConfig, "origin", "main");
    CHECK(!p.TwoSteps && p.Why == "branch.main.rebase");
    CHECK(SalGitPullPlan(s, sgpaMerge, "origin", "main").TwoSteps); // a flag overrides the configuration
    s = b;
    s.PullFf = "sometimes";
    CHECK(SalGitPullPlan(s, sgpaMerge, "origin", "main").Why == "pull.ff");
    // autostash: explicit for a rebase, only pull.autostash for a merge
    s = b;
    s.RebaseAutoStash = "true";
    p = SalGitPullPlan(s, sgpaRebase, "origin", "main");
    CHECK(p.AsRebase == "--autostash" && p.AsMerge.empty());
    s.PullAutoStash = "false";
    p = SalGitPullPlan(s, sgpaMerge, "origin", "main");
    CHECK(p.AsRebase == "--no-autostash" && p.AsMerge == "--no-autostash");
    CHECK(GitArgs451(SalGitPullStepB(p, "M", false, "", false)) == "merge --progress --no-edit --no-autostash FETCH_HEAD");
    s.PullAutoStash = "maybe";
    CHECK(SalGitPullPlan(s, sgpaMerge, "origin", "main").Why == "pull.autostash");
    // a dirty tree: a rebase without an autostash is refused by the pull before it fetches
    s = b;
    s.DirtyTracked = true;
    p = SalGitPullPlan(s, sgpaRebase, "origin", "main");
    CHECK(!p.TwoSteps && p.Why.empty());
    CHECK(SalGitPullPlan(s, sgpaMerge, "origin", "main").TwoSteps); // a merge carries the changes
    s.RebaseAutoStash = "yes";
    CHECK(SalGitPullPlan(s, sgpaRebase, "origin", "main").TwoSteps);

    // one pull: the cases two steps would not be the pull
    s = b;
    s.SubmoduleRecurse = "true";
    p = SalGitPullPlan(s, sgpaRebase, "origin", "main");
    CHECK(!p.TwoSteps && p.Why == "submodule.recurse");
    s.SubmoduleRecurse = "false";
    CHECK(SalGitPullPlan(s, sgpaRebase, "origin", "main").TwoSteps);
    s = b;
    s.InProgress = true; // a merge, rebase, cherry-pick or revert in progress, unmerged files
    CHECK(!SalGitPullPlan(s, sgpaMerge, "origin", "main").TwoSteps);
    s = b;
    s.Unborn = true;
    CHECK(!SalGitPullPlan(s, sgpaMerge, "origin", "main").TwoSteps);
    s = b;
    s.Branch.clear(); // detached HEAD
    CHECK(!SalGitPullPlan(s, sgpaMerge, "origin", "main").TwoSteps);
    s = b;
    s.RemoteFetch.push_back({"origin", "+refs/heads/*:refs/heads/*"}); // the fetch could move the branch
    p = SalGitPullPlan(s, sgpaMerge, "origin", "main");
    CHECK(!p.TwoSteps && p.Why == "remote.origin.fetch");
    s = b;
    s.RemoteFetch.push_back({"origin", "^refs/heads/secret"}); // a negative refspec is fine
    s.RemoteFetch.push_back({"other", "+refs/heads/*:refs/heads/*"}); // another remote's
    CHECK(SalGitPullPlan(s, sgpaMerge, "origin", "main").TwoSteps);
    s = b;
    s.MergeRefs = {"refs/heads/a", "refs/heads/b"};
    p = SalGitPullPlan(s, sgpaMerge, "", "");
    CHECK(!p.TwoSteps && p.Why == "branch.main.merge");
    CHECK(SalGitPullPlan(s, sgpaMerge, "origin", "main").TwoSteps); // an explicit branch
    s.MergeRefs.clear();
    CHECK(!SalGitPullPlan(s, sgpaMerge, "", "").TwoSteps); // no upstream: the pull says so itself
    s = b;
    CHECK(!SalGitPullPlan(s, sgpaMerge, "upstream", "").TwoSteps); // another remote without a branch
    CHECK(SalGitPullPlan(s, sgpaMerge, "upstream", "main").TwoSteps);
    CHECK(!SalGitPullPlan(s, sgpaMerge, "origin", "refs/heads/main").TwoSteps);
    CHECK(!SalGitPullPlan(s, sgpaMerge, "origin", "HEAD").TwoSteps);
    CHECK(!SalGitPullPlan(s, sgpaMerge, "origin", "tags/v1").TwoSteps);
    s.BranchRemote.clear();
    CHECK(!SalGitPullPlan(s, sgpaMerge, "", "").TwoSteps);

    // GIT_REFLOG_ACTION: the pull's arguments
    CHECK(SalGitPullReflogAction({"pull", "--progress", "--no-edit", "--no-rebase", "--end-of-options", "origin", "main"}) ==
          "pull --progress --no-edit --no-rebase --end-of-options origin main");

    // review 451: a refspec or an expression typed as the branch is one pull
    CHECK(SalGitPullPlainBranch("main") && SalGitPullPlainBranch("feature/x-1") && SalGitPullPlainBranch("release.2"));
    CHECK(!SalGitPullPlainBranch("main:main") && !SalGitPullPlainBranch("+main") && !SalGitPullPlainBranch("ma*") &&
          !SalGitPullPlainBranch("-x") && !SalGitPullPlainBranch("a..b") && !SalGitPullPlainBranch("main@{1}") &&
          !SalGitPullPlainBranch("main^") && !SalGitPullPlainBranch("a b") && !SalGitPullPlainBranch("x.lock") &&
          !SalGitPullPlainBranch("@") && !SalGitPullPlainBranch(""));
    s = b;
    CHECK(!SalGitPullPlan(s, sgpaMerge, "origin", "main:main").TwoSteps);
    CHECK(!SalGitPullPlan(s, sgpaRebase, "origin", "+main").TwoSteps);
    // Git's booleans: an integer is one (submodule.recurse=2 is true)
    CHECK(SalGitConfigBool("2") == 1 && SalGitConfigBool("-1") == 1 && SalGitConfigBool("10k") == 1 && SalGitConfigBool("-0") == 0);
    // round 2: only the plain decimal form; Git's other readings (octal, hex, out of range) are -1
    CHECK(SalGitConfigBool(" 1") == -1 && SalGitConfigBool("0x10") == -1 && SalGitConfigBool("08") == -1 && SalGitConfigBool("00") == -1);
    CHECK(SalGitConfigBool("2g") == -1 && SalGitConfigBool("2147483648") == -1 && SalGitConfigBool("99999999999999999999") == -1);
    CHECK(SalGitConfigBool("2047m") == 1 && SalGitConfigBool("-2147483648") == 1 && SalGitConfigBool("2147483647") == 1);
    CHECK(SalGitConfigBool("2x") == -1 && SalGitConfigBool("+") == -1 && SalGitConfigBool("interactive") == -1);
    s.SubmoduleRecurse = "2";
    CHECK(SalGitPullPlan(s, sgpaMerge, "origin", "main").Why == "submodule.recurse");
    s.SubmoduleRecurse = " 1"; // Git: true; not known here - one pull
    CHECK(SalGitPullPlan(s, sgpaMerge, "origin", "main").Why == "submodule.recurse");
    s.SubmoduleRecurse = "false";
    CHECK(SalGitPullPlan(s, sgpaMerge, "origin", "main").TwoSteps);
    s.SubmoduleRecurse.clear();
    s.PullRebase = "08"; // Git refuses it: the pull itself says so
    CHECK(!SalGitPullPlan(s, sgpaConfig, "origin", "main").TwoSteps);
    s.PullRebase.clear();
    // a boolean key set to nothing is false, not unset
    c = SalGitPullConfigFromList(GitConfigList451({"pull.ff\n", "branch.main.rebase\n", "pull.rebase\ntrue", "pull.autostash\n",
                                                   "rebase.autostash\ntrue", "branch.main.merge\nrefs/heads/main", "branch.main.remote\norigin"}),
                                 "main");
    CHECK(c.PullFf == "false" && c.BranchRebase == "false" && c.PullAutoStash == "false");
    c.Upstream = "refs/remotes/origin/main";
    p = SalGitPullPlan(c, sgpaConfig, "origin", "main");
    CHECK(p.TwoSteps && !p.RebasePath && p.MergeFf == "--no-ff" && p.AsMerge == "--no-autostash"); // branch.main.rebase= wins: a merge
    p = SalGitPullPlan(c, sgpaMerge, "origin", "main");
    CHECK(p.MergeFf == "--no-ff");
    c.DirtyTracked = true;
    CHECK(!SalGitPullPlan(c, sgpaRebase, "origin", "main").TwoSteps); // pull.autostash= is false: the pull refuses itself

    // FETCH_HEAD: the lines to merge, as the pull reads them
    std::vector<std::string> oids = SalGitFetchHeadMergeOids("aaa\t\tbranch 'main' of x\nbbb\tnot-for-merge\tbranch 'dev' of x\n");
    CHECK(oids.size() == 1 && oids[0] == "aaa");
    CHECK(SalGitFetchHeadMergeOids("bbb\tnot-for-merge\tbranch 'dev' of x\n").empty());
    CHECK(SalGitFetchHeadMergeOids("").empty() && SalGitFetchHeadMergeOids("aaa\t\tx\nccc\t\ty").size() == 2);
}

static void TestGitMessages451()
{
    // what keeps a band or a window: remote messages, hints, warnings, a commit's stderr
    CHECK(CSalGitOutputBuffer::IsMessage("remote: Create a pull request for 'x' on GitHub by visiting:", false));
    CHECK(!CSalGitOutputBuffer::IsMessage("remote: Counting objects: 100% (3/3), done.", false));
    CHECK(!CSalGitOutputBuffer::IsMessage("remote: Total 3 (delta 0), reused 0 (delta 0)", false));
    CHECK(CSalGitOutputBuffer::IsMessage("hint: Updates were rejected because the tip of your current branch is behind", false));
    CHECK(CSalGitOutputBuffer::IsMessage("warning: redirecting to https://example.org/r.git/", false));
    CHECK(CSalGitOutputBuffer::IsMessage("fixture hook says hello", true));
    CHECK(!CSalGitOutputBuffer::IsMessage("fixture hook says hello", false));
    // the line-ending notes of core.autocrlf are routine (probe 451, QUICK)
    CHECK(!CSalGitOutputBuffer::IsMessage("warning: in the working copy of 'quick.txt', LF will be replaced by CRLF the next time Git touches it", false));
    CHECK(!CSalGitOutputBuffer::IsMessage("warning: in the working copy of 'a.txt', CRLF will be replaced by LF the next time Git touches it", true));
    CHECK(!CSalGitOutputBuffer::IsMessage("warning: LF will be replaced by CRLF in a.txt.", false));
    CHECK(CSalGitOutputBuffer::IsMessage("warning: something else will be replaced by a newer thing", false));
    CSalGitOutputBuffer b;
    b.Add("warning: in the working copy of 'q.txt', LF will be replaced by CRLF the next time Git touches it\n", false, true, false);
    CHECK(!b.HasMessage);
}

static void TestSvgPixels451()
{
    // the tree's nanosvgrast writes premultiplied B, G, R, A (Open Salamander's patch): a #0F6CBD
    // square reaches the DIB as blue, never orange (the Git Client's icons, probe 451)
    char svg[] = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"4\" height=\"4\"><rect x=\"0\" y=\"0\" width=\"4\" height=\"4\" fill=\"#0F6CBD\"/></svg>";
    NSVGimage* img = nsvgParse(svg, "px", 96.0f);
    CHECK(img != NULL);
    unsigned char px[4 * 4 * 4] = {}, dib[4 * 4 * 4] = {};
    if (img != NULL)
    {
        NSVGrasterizer* rast = nsvgCreateRasterizer();
        nsvgRasterize(rast, img, 0, 0, 1.0f, px, 4, 4, 16);
        nsvgDeleteRasterizer(rast);
        nsvgDelete(img);
    }
    int i = 4 * (1 * 4 + 1); // an inner pixel
    CHECK(px[i + 0] == 0xBD && px[i + 1] == 0x6C && px[i + 2] == 0x0F && px[i + 3] == 255); // B, G, R, A
    SalSvgPixelsToDib(px, dib, 16, true, false, 0, 0, 0);
    CHECK(dib[i + 0] == 0xBD && dib[i + 1] == 0x6C && dib[i + 2] == 0x0F && dib[i + 3] == 255); // DIB: B, G, R
    SalSvgPixelsToDib(px, dib, 16, false, false, 0, 0, 0);
    CHECK(dib[i + 0] == 0xBD && dib[i + 2] == 0x0F);
    // half coverage: premultiplied stays, straight is restored; transparent is zero
    const unsigned char half[8] = {0x5F, 0x36, 0x08, 128, 9, 9, 9, 0};
    unsigned char o[8] = {};
    SalSvgPixelsToDib(half, o, 2, true, false, 0, 0, 0);
    CHECK(o[0] == 0x5F && o[1] == 0x36 && o[2] == 0x08 && o[3] == 128 && o[7] == 0);
    SalSvgPixelsToDib(half, o, 2, false, false, 0, 0, 0);
    CHECK(o[0] == 0xBD && o[1] == 0x6C && o[2] == 0x10 && o[3] == 128); // (v * 255 + 64) / 128
    CHECK(o[4] == 0 && o[5] == 0 && o[6] == 0 && o[7] == 0);
    // one colour (R 0xC5, G 0x0F, B 0x1F): only the coverage kept, in the DIB's order
    SalSvgPixelsToDib(half, o, 1, true, true, 0xC5, 0x0F, 0x1F);
    CHECK(o[0] == (0x1F * 128 + 127) / 255 && o[1] == (0x0F * 128 + 127) / 255 && o[2] == (0xC5 * 128 + 127) / 255 && o[3] == 128);
    SalSvgPixelsToDib(half, o, 1, false, true, 0xC5, 0x0F, 0x1F);
    CHECK(o[0] == 0x1F && o[1] == 0x0F && o[2] == 0xC5 && o[3] == 128);
}

static void TestGitUrlHost451()
{
    CHECK(SalGitUrlHost("https://github.com/a/b.git") == "github.com");
    // a remote helper: the address's host when it is a URL, else none (probe 451)
    CHECK(SalGitUrlHost("ext::C:/Program% Files/Python/python.exe relay.py %S C:/r.git") == "");
    CHECK(SalGitUrlHost("ext::ssh -p 22 host.example %S r.git") == "");
    CHECK(SalGitUrlHost("codecommit::https://git-codecommit.eu-west-1.amazonaws.com/v1/repos/r") == "git-codecommit.eu-west-1.amazonaws.com");
    CHECK(SalGitUrlHost("persistent-https::https://x.example/r") == "x.example");
    CHECK(SalGitUrlHost("host.local:team/r.git") == "host.local"); // scp-like stays
    CHECK(SalGitUrlHost("C:/repos/r.git") == "");
    CHECK(SalGitUrlHost("https://user:secret@example.org:8443/x") == "example.org"); // never the password
    CHECK(SalGitUrlHost("ssh://git@host.local:2222/r.git") == "host.local");
    CHECK(SalGitUrlHost("git@github.com:a/b.git") == "github.com");
    CHECK(SalGitUrlHost("host:repo") == "host");
    CHECK(SalGitUrlHost("https://[::1]:8080/r") == "::1");
    CHECK(SalGitUrlHost("HTTPS://Example.com") == "Example.com");
    CHECK(SalGitUrlHost("file:///C:/repos/x").empty());
    CHECK(SalGitUrlHost("C:\\repos\\x").empty());
    CHECK(SalGitUrlHost("C:/repos/x").empty());
    CHECK(SalGitUrlHost("../other/repo").empty());
    CHECK(SalGitUrlHost("//server/share/repo").empty());
    CHECK(SalGitUrlHost("./a:b").empty());
    CHECK(SalGitUrlHost("").empty());
}

// where a push that names nothing goes: %(push), the 9th field of SALGIT_REFS_FORMAT (review 451 round 5:
// the window showed the upstream's remote while Git pushed to remote.pushDefault)
static void TestGitRefsPush451()
{
    CHECK(std::string(SALGIT_REFS_FORMAT).find("%(symref)%00%(push)%00%(push:remotename)%1e") != std::string::npos);
    const std::string o(40, 'a');
    std::string out = o + '\0' + "refs/heads/main" + '\0' + "commit" + '\0' + "" + '\0' + "refs/remotes/upstream/main" + '\0' + "*" + '\0' + "" +
                      '\0' + "" + '\0' + "refs/remotes/fork/main" + '\0' + "fork" + "\x1e\n";
    // an older record of 8 fields still parses (no push)
    out += o + '\0' + "refs/heads/old" + '\0' + "commit" + '\0' + "" + '\0' + "" + '\0' + " " + '\0' + "" + '\0' + "" + "\x1e\n";
    std::vector<CSalGitRef> r = SalGitParseRefs(out);
    CHECK(r.size() == 2);
    if (r.size() == 2)
    {
        CHECK(r[0].Upstream == "refs/remotes/upstream/main" && r[0].Push == "refs/remotes/fork/main" && r[0].IsHead);
        CHECK(r[0].PushRemote == "fork");
        CHECK(r[1].Name == "old" && r[1].Push.empty() && r[1].PushRemote.empty());
    }
    // the destination of a push that names nothing (review 451 round 6, measured with git 2.51.1)
    std::string rem, br;
    CHECK(SalGitPushDest("main", "refs/remotes/fork/main", "fork", &rem, &br) && rem == "fork" && br == "main");
    // push.default=simple to a fork: %(push) empty, Git pushes the local name to the fork
    CHECK(SalGitPushDest("trk", "", "fork", &rem, &br) && rem == "fork" && br == "trk");
    // push.default=upstream with another name; a remote name with '/'
    CHECK(SalGitPushDest("trk", "refs/remotes/origin/main", "origin", &rem, &br) && br == "main");
    CHECK(SalGitPushDest("x", "refs/remotes/team/a/x", "team/a", &rem, &br) && rem == "team/a" && br == "x");
    // a custom fetch refspec (refs/remotes/mirror/...) of remote origin: the local name - a guess for the
    // window; a rejection takes the branch from Git's own line (SalGitPushRejectedIncludes, round 7)
    CHECK(SalGitPushDest("trk", "refs/remotes/mirror/trk", "origin", &rem, &br) && rem == "origin" && br == "trk");
    // no remote, the repository itself
    CHECK(!SalGitPushDest("main", "", "", &rem, &br) && rem.empty() && br.empty());
    CHECK(!SalGitPushDest("main", "refs/heads/x", ".", &rem, &br));
    // which branch was rejected (push.default=matching sends several)
    const std::string rej = "To ../r.git\n ! [rejected]        dev -> dev (fetch first)\n   1a2b..3c4d  main -> main\nerror: failed to push some refs\n";
    CHECK(SalGitPushRejectedIncludes(rej, "dev") && !SalGitPushRejectedIncludes(rej, "main"));
    CHECK(SalGitPushRejectedIncludes(" ! [rejected]        refs/heads/main -> main (non-fast-forward)\n", "main"));
    CHECK(SalGitPushRejectedIncludes("hint: Updates were rejected because the tip of your current branch is behind\n", "main"));
    // where the rejected branch went, from Git's own line (round 7: remote.origin.push=refs/heads/*:refs/heads/me/*,
    // push.default=upstream with another name - no derived rule knows it)
    std::string d = "x";
    CHECK(SalGitPushRejectedIncludes(" ! [rejected]        main -> me/main (fetch first)\r\n", "main", &d) && d == "me/main");
    CHECK(SalGitPushRejectedIncludes(" ! [rejected]        trk -> other (non-fast-forward)\n", "trk", &d) && d == "other");
    CHECK(SalGitPushRejectedIncludes(rej, "dev", &d) && d == "dev");
    CHECK(SalGitPushRejectedIncludes(" ! [rejected]        main -> refs/notes/x (fetch first)\n", "main", &d) && d == "refs/notes/x");
    CHECK(SalGitPushRejectedIncludes("hint: Updates were rejected\n", "main", &d) && d.empty());
    CHECK(!SalGitPushRejectedIncludes(rej, "main", &d) && d.empty());
    // a remote hook's echo is no status line of Git's (round 8)
    const std::string echo = "remote:  ! [rejected]        main -> evil (fetch first)\nTo ../r4.git\n   8eba397..4c6c879  dev -> dev\n ! [rejected]        main -> main (fetch first)\n";
    CHECK(SalGitPushRejectedIncludes(echo, "main", &d) && d == "main");
    CHECK(SalGitPushRejectedIncludes(" ! [rejected]        main -> main (fetch first)\n", "main", &d) && d == "main");
}

static void TestGitProgress451()
{
    TestGitRefsPush451();
    TestGitUrlHost451();
    TestGitMessages451();
    TestSvgPixels451();
    TestGitStepKinds451();
    TestGitProgressClassify451();
    TestGitOutputBuffer451();
    TestGitElapsedAndTiming451();
    TestGitPullPlan451();
}
