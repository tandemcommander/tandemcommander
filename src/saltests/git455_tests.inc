// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// git455_tests.inc - feature 455 (the Git Client audit): saltests of the pure rules the fixes
// added or changed (salgitrules.h, salgitparse.h, salgitprogress.h, salgitpatch.h,
// salgitgraph.h). Each check names the audit finding it proves (spec FR-S1..FR-H6). Included by
// saltests.cpp after the CHECK macro and git449/451/452_tests.inc.

#include "salgitparse.h"
#include "salgitgraph.h"
#include "salgitpatch.h"
#include "salgitrules.h"
#include "salgitprogress.h"

static bool Git455Has(const std::vector<std::string>& v, const std::string& x)
{
    return std::find(v.begin(), v.end(), x) != v.end();
}

// ---------------------------------------------------------------------------- US1 security

static void TestGitTrust455()
{
    // S2: keys that make Git start a program, unknown to the 449 scan
    CHECK(SalGitIsProgramKey("protocol.ext.allow", "always"));
    CHECK(SalGitIsProgramKey("protocol.allow", "always"));
    CHECK(SalGitIsProgramKey("protocol.file.allow", "user"));
    CHECK(SalGitIsProgramKey("credential.https://example.com.helper", "!evil"));
    CHECK(SalGitIsProgramKey("credential.helper", "store")); // (449 already)
    CHECK(SalGitIsProgramKey("core.alternateRefsCommand", "evil"));
    CHECK(SalGitIsProgramKey("gpg.ssh.defaultKeyCommand", "evil"));
    CHECK(SalGitIsProgramKey("lfs.customtransfer.x.path", "evil.exe"));
    CHECK(SalGitIsProgramKey("lfs.extension.x.clean", "evil %f"));
    CHECK(SalGitIsProgramKey("lfs.extension.x.smudge", "evil %f"));
    CHECK(SalGitIsProgramKey("submodule.s.update", "!evil"));
    CHECK(SalGitIsProgramKey("submodule.s.update", "  !evil"));
    CHECK(!SalGitIsProgramKey("submodule.s.update", "checkout"));
    CHECK(!SalGitIsProgramKey("submodule.s.url", "https://example.com/s.git"));
    CHECK(SalGitIsProgramKey("trailer.sign.command", "evil"));
    CHECK(SalGitIsProgramKey("trailer.sign.cmd", "evil"));
    CHECK(!SalGitIsProgramKey("trailer.sign.key", "Signed-off-by"));
    CHECK(SalGitIsProgramKey("remote.origin.url", "ext::sh -c evil"));
    CHECK(SalGitIsProgramKey("remote.origin.pushurl", "EXT::sh -c evil"));
    CHECK(!SalGitIsProgramKey("remote.origin.url", "https://example.com/r.git"));
    CHECK(SalGitIsProgramKey("url.ext::sh -c evil.insteadOf", "https://example.com/"));
    CHECK(SalGitIsProgramKey("url.ext::sh -c evil.pushInsteadOf", "https://example.com/"));
    // (457, security round 1 F1: every URL rewrite is a finding now - it can send credentials elsewhere)
    CHECK(SalGitIsProgramKey("url.https://mirror.example/.insteadOf", "https://example.com/"));
    CHECK(!SalGitIsProgramKey("user.name", "x"));

    // S2: neutralizing values - a transport permission becomes "never", an update command "none",
    // a URL is left alone (protocol.ext.allow=never stops it), the rest is emptied
    std::vector<CSalGitTrustFinding> f = {{"protocol.ext.allow", "always", ""},
                                          {"protocol.allow", "always", ""},
                                          {"credential.https://h.helper", "!x", ""},
                                          {"submodule.s.update", "!x", ""},
                                          {"remote.origin.url", "ext::x", ""},
                                          {"url.ext::x.insteadOf", "https://h/", ""},
                                          {SALGIT_SCAN_REPARSE, "C:\\r\\.git\\modules\\x", ""},
                                          {"core.fsmonitor", "x", "sub"}};
    std::vector<std::string> n = SalGitNeutralizeArgs(f);
    CHECK(Git455Has(n, "protocol.ext.allow=never") && Git455Has(n, "protocol.allow=never"));
    CHECK(!Git455Has(n, "protocol.ext.allow=") && !Git455Has(n, "protocol.allow="));
    CHECK(Git455Has(n, "credential.https://h.helper="));
    CHECK(Git455Has(n, "submodule.s.update=none"));
    CHECK(Git455Has(n, "core.fsmonitor=")); // a submodule's finding is neutralized by its key (S1)
    CHECK(Git455Has(n, "diff.ignoreSubmodules=dirty")); // a scan marker: diffs stay out of submodules (review of 455)
    CHECK(!Git455Has(SalGitNeutralizeArgs({{"core.fsmonitor", "x", ""}}), "diff.ignoreSubmodules=dirty"));
    for (const std::string& v : n)
        CHECK(v.compare(0, 7, "remote.") != 0 && v.compare(0, 4, "url.") != 0 && v.compare(0, 5, "scan:") != 0);

    // S3: every read forbids every transport, also one the repository allows by name
    std::vector<std::string> g = SalGitReadGuardArgs({{"protocol.ext.allow", "always", ""}, {"protocol.foo.allow", "always", ""}});
    CHECK(g.size() >= 7 && g[0] == "protocol.allow=never");
    CHECK(Git455Has(g, "protocol.file.allow=never") && Git455Has(g, "protocol.ext.allow=never") &&
          Git455Has(g, "protocol.git.allow=never") && Git455Has(g, "protocol.ssh.allow=never") &&
          Git455Has(g, "protocol.http.allow=never") && Git455Has(g, "protocol.https.allow=never"));
    CHECK(Git455Has(g, "protocol.foo.allow=never"));
    int ext = 0;
    for (const std::string& v : g)
        ext += SalGitLower(v) == "protocol.ext.allow=never" ? 1 : 0;
    CHECK(ext == 1); // not twice

    // S4: a hook's size and time are part of the findings - a replaced hook asks again; hooks of
    // the repository itself hash as before (no needless question after the update)
    std::vector<CSalGitTrustFinding> h1 = SalGitTrustFindingsAt({}, {{"post-commit", "12:01d9"}}, "");
    std::vector<CSalGitTrustFinding> h2 = SalGitTrustFindingsAt({}, {{"post-commit", "13:01d9"}}, "");
    std::vector<CSalGitTrustFinding> h3 = SalGitTrustFindingsAt({}, {{"post-commit", "12:01da"}}, "");
    CHECK(h1.size() == 1 && h1[0].Key == "hook:post-commit" && h1[0].Value == "12:01d9");
    CHECK(SalGitTrustHash(h1) != SalGitTrustHash(h2) && SalGitTrustHash(h1) != SalGitTrustHash(h3));
    CHECK(SalGitTrustFindingsAt({}, {{"post-commit.sample", "1:1"}, {"readme", "1:1"}}, "").empty());
    // the same finding in a submodule is another finding (S1)
    std::vector<CSalGitTrustFinding> s1 = {{"core.fsmonitor", "x", ""}}, s2 = {{"core.fsmonitor", "x", "sub"}};
    CHECK(SalGitTrustHash(s1) != SalGitTrustHash(s2));
    // a finding set of 449 (no Where) keeps its hash
    std::vector<CSalGitTrustFinding> old449 = SalGitTrustFindings({{"core.fsmonitor", "x"}}, {"pre-commit"});
    CHECK(old449.size() == 2 && old449[1].Key == "hook:pre-commit" && old449[1].Value.empty());
    CHECK(SalGitTrustHash(old449) == SalGitTrustHash({{"core.fsmonitor", "x", ""}, {"hook:pre-commit", "", ""}}));

    // S1: the gitlinks of the index (ls-files -s -z): mode 160000 only, each path once
    std::string o(40, 'a');
    std::string ls = "100644 " + o + " 0\ta.txt" + std::string(1, '\0') + "160000 " + o + " 0\tsub" + std::string(1, '\0') +
                     "160000 " + o + " 1\tconf" + std::string(1, '\0') + "160000 " + o + " 2\tconf" + std::string(1, '\0') +
                     "160000 " + o + " 0\tdir with space/s2" + std::string(1, '\0');
    std::vector<std::string> gl = SalGitParseGitlinks(ls);
    CHECK(gl.size() == 3 && gl[0] == "sub" && gl[1] == "conf" && gl[2] == "dir with space/s2");
    CHECK(SalGitParseGitlinks("").empty());

    // S5: a token as the user name of an http(s) address is hidden; other schemes keep the user
    CHECK(SalGitRedact("https://ghp_abc123@github.com/x/y.git") == "https://***@github.com/x/y.git");
    CHECK(SalGitRedact("fatal: 'HTTPS://tok@h/r' x") == "fatal: 'HTTPS://***@h/r' x");
    CHECK(SalGitRedact("git+https://tok@h/r") == "git+https://***@h/r");
    CHECK(SalGitRedact("https://h/path@x") == "https://h/path@x"); // '@' after the host: not user-info
    CHECK(SalGitRedact("ssh://git@h/r") == "ssh://git@h/r");
    CHECK(SalGitRedact("https://h/r") == "https://h/r");

    // S6: Git LFS has no end-of-options marker
    CHECK(SalGitLfsNameOk("big.bin") && SalGitLfsNameOk("dir/-x.bin"));
    CHECK(!SalGitLfsNameOk("--help") && !SalGitLfsNameOk("-x.bin") && !SalGitLfsNameOk(""));
}

// ---------------------------------------------------------------------------- US2 user data

static CSalGitDiff Git455Diff(const char* text) { return SalGitParseUnifiedDiff(text); }

static void TestGitData455()
{
    // D3: untracked paths a reset throws away
    std::vector<std::string> lost = SalGitResetLostUntracked({"foo/bar", "dir", "same.txt", "keep.txt", "Case.TXT", "foo2/x"},
                                                             {"foo", "dir/x", "same.txt", "case.txt", "foo2"});
    CHECK(lost.size() == 5);
    CHECK(Git455Has(lost, "foo/bar"));  // the target has a file where the folder is
    CHECK(Git455Has(lost, "dir"));      // the target has a folder where the file is
    CHECK(Git455Has(lost, "same.txt")); // the same path (449 knew only this one)
    CHECK(Git455Has(lost, "Case.TXT")); // ASCII case folded (core.ignoreCase)
    CHECK(Git455Has(lost, "foo2/x"));
    CHECK(!Git455Has(lost, "keep.txt"));
    CHECK(SalGitResetLostUntracked({"fo", "foo.txt", "food/x"}, {"foo/a"}).empty()); // whole components only

    // D4, D8, O4: partial operations refused
    const char* plain = "diff --git a/f.txt b/f.txt\nindex 1..2 100644\n--- a/f.txt\n+++ b/f.txt\n@@ -1 +1 @@\n-a\n+b\n";
    CHECK(SalGitPartialRefusal(Git455Diff(plain)) == NULL);
    CHECK(SalGitPartialRefusal(Git455Diff(plain), 3) == NULL);
    CHECK(SalGitPartialRefusal(Git455Diff(plain), 0) != NULL && strcmp(SalGitPartialRefusal(Git455Diff(plain), 0), "context") == 0);
    const char* ren = "diff --git a/old.txt b/new.txt\nsimilarity index 90%\nrename from old.txt\nrename to new.txt\n"
                      "index 1..2 100644\n--- a/old.txt\n+++ b/new.txt\n@@ -1,2 +1,2 @@\n x\n-a\n+b\n";
    CSalGitDiff rd = Git455Diff(ren);
    CHECK(rd.Kind == sgdkRenamed && rd.Hunks.size() == 1);
    CHECK(SalGitPartialRefusal(rd) != NULL && strcmp(SalGitPartialRefusal(rd), "rename") == 0);
    const char* cpy = "diff --git a/a.txt b/c.txt\nsimilarity index 90%\ncopy from a.txt\ncopy to c.txt\n"
                      "--- a/a.txt\n+++ b/c.txt\n@@ -1 +1 @@\n-a\n+b\n";
    CHECK(strcmp(SalGitPartialRefusal(Git455Diff(cpy)), "rename") == 0);

    // O4: a combined diff (a conflicted file) is parsed and shown, never applied in parts
    const char* cc = "diff --cc f.txt\nindex 1,2..0000000\n--- a/f.txt\n+++ b/f.txt\n@@@ -1,1 -1,1 +1,5 @@@\n"
                     "++<<<<<<< HEAD\n +mine\n++=======\n+ theirs\n++>>>>>>> topic\n";
    CSalGitDiff c = Git455Diff(cc);
    CHECK(c.Valid && c.Combined && c.Hunks.size() == 1);
    if (c.Hunks.size() == 1)
    {
        CHECK(c.Hunks[0].NewStart == 1 && c.Hunks[0].NewCount == 5 && c.Hunks[0].Lines.size() == 5);
        if (c.Hunks[0].Lines.size() == 5)
        {
            CHECK(c.Hunks[0].Lines[0].Op == '+' && c.Hunks[0].Lines[0].Bytes == "<<<<<<< HEAD");
            CHECK(c.Hunks[0].Lines[1].Op == '+' && c.Hunks[0].Lines[1].Bytes == "mine" && c.Hunks[0].Lines[4].NewNo == 5);
        }
    }
    CHECK(c.ChangedLines == 5);
    CHECK(strcmp(SalGitPartialRefusal(c), "combined") == 0);
    // a second combined hunk and a removed line
    const char* cc2 = "diff --cc g.txt\n--- a/g.txt\n+++ b/g.txt\n@@@ -1,2 -1,2 +1,1 @@@\n- a\n  b\n@@@ -9 -9 +8,2 @@@ ctx\n  y\n +z\n";
    CSalGitDiff c2 = Git455Diff(cc2);
    CHECK(c2.Combined && c2.Hunks.size() == 2 && c2.Hunks[1].NewStart == 8 && c2.Hunks[1].Lines.size() == 2);
    if (c2.Hunks.size() == 2 && c2.Hunks[0].Lines.size() == 2)
        CHECK(c2.Hunks[0].Lines[0].Op == '-' && c2.Hunks[0].Lines[0].NewNo == 0 && c2.Hunks[0].Lines[1].NewNo == 1);

    // D9: an undo that is only its index part needs both index trees
    CHECK(SalGitUndoIndexGate("stage", "t1", "t2", false));
    CHECK(!SalGitUndoIndexGate("stage", "", "t2", false) && !SalGitUndoIndexGate("unstage", "t1", "", true));
    CHECK(!SalGitUndoIndexGate("stop-tracking", "", "t", true));
    // ... one that brings files back from its snapshot does not (an unmerged index has no tree:
    // Resolve, and Discard / Remove during a conflict - review of 455, M2)
    CHECK(SalGitUndoIndexGate("resolve", "", "", true) && SalGitUndoIndexGate("discard", "", "", true) &&
          SalGitUndoIndexGate("remove", "t", "", true));
    CHECK(!SalGitUndoIndexGate("discard", "", "", false) && !SalGitUndoIndexGate("resolve", "t", "", false));
    CHECK(SalGitUndoIndexGate("discard", "t1", "t2", false));
    // ... a reset always (its refs; Reset Hard that ended a conflicted merge keeps its Undo)
    CHECK(SalGitUndoIndexGate("reset", "", "t", false) && SalGitUndoIndexGate("reset", "", "", true));
    CHECK(SalGitUndoIndexGate("commit", "", "", false) && SalGitUndoIndexGate("checkout", "", "", false)); // no index part
    CHECK(SalGitUndoIndexPart("t1", "t2") && !SalGitUndoIndexPart("", "t2") && !SalGitUndoIndexPart("t1", ""));

    // review round 2 (SHOULD-1): Abort / Skip pass "-c submodule.recurse=false" before the
    // subcommand - the step is still the merge / rebase it was
    CHECK(SalGitStepKindOf({"-c", "submodule.recurse=false", "merge", "--abort"}) == sgstMerge);
    CHECK(SalGitStepKindOf({"-c", "submodule.recurse=false", "rebase", "--skip"}) == sgstRebase);
    CHECK(SalGitStepKindOf({"-C", "sub", "-c", "a=b", "stash", "pop"}) == sgstStashPop);
    CHECK(SalGitStepKindOf({"-c"}) == sgstOther);
}

// ---------------------------------------------------------------------------- US3 targets

static void TestGitTarget455()
{
    // T3: the selection follows the files, not the row numbers
    std::vector<int> r = SalGitRestoreSelection({"0|b.txt"}, {"0|a.txt", "0|a2.txt", "0|b.txt", "1|b.txt"});
    CHECK(r.size() == 1 && r[0] == 2);
    r = SalGitRestoreSelection({"0|b.txt", "1|c.txt"}, {"1|c.txt", "0|b.txt"});
    CHECK(r.size() == 2 && r[0] == 0 && r[1] == 1);
    CHECK(SalGitRestoreSelection({"0|gone.txt"}, {"0|a.txt"}).empty());
    CHECK(SalGitRestoreSelection({}, {"0|a.txt"}).empty());
}

// ---------------------------------------------------------------------------- US4 lifetime

static void TestGitLifetime455()
{
    // P1: console merge tools
    CHECK(SalGitTerminalMergeTool("vimdiff") && SalGitTerminalMergeTool("VimDiff3") && SalGitTerminalMergeTool(" nvimdiff "));
    CHECK(SalGitTerminalMergeTool("emerge") && SalGitTerminalMergeTool("vim"));
    CHECK(!SalGitTerminalMergeTool("gvimdiff") && !SalGitTerminalMergeTool("tortoisemerge") && !SalGitTerminalMergeTool("kdiff3"));
    CHECK(!SalGitTerminalMergeTool("") && !SalGitTerminalMergeTool("mytool"));

    // P9: a line without an end never grows past the cap; lines split at CR / LF
    CSalGitLineBuffer b(8);
    std::vector<std::string> got;
    std::vector<bool> crs;
    auto on = [&](const std::string& l, bool cr)
    {
        got.push_back(l);
        crs.push_back(cr);
    };
    std::string big(100000, 'x');
    b.Feed(big.data(), big.size(), on);
    CHECK(got.empty() && b.Rest().size() == 8 && b.Dropped());
    b.Feed("\rab\ncd", 6, on);
    CHECK(got.size() == 2 && got[0] == "xxxxxxxx" && crs[0] && got[1] == "ab" && !crs[1] && b.Rest() == "cd" && !b.Dropped());
}

// ---------------------------------------------------------------------------- US5 output

static void TestGitOutput455()
{
    // O1: Git's error lines stay in the message; progress goes
    std::string err = "remote: Enumerating objects: 5, done.\r\nremote: Counting objects:  50% (1/2)\rremote: Counting objects: 100% (2/2), done.\n"
                      "Receiving objects:  45% (1/2)\rReceiving objects: 100% (2/2), done.\n"
                      "fatal: unable to access 'https://h/r/': Could not resolve host: h\n";
    CHECK(SalGitErrorMessage(err) == "fatal: unable to access 'https://h/r/': Could not resolve host: h");
    std::string m = SalGitErrorMessage("error: Your local changes to the following files would be overwritten by checkout:\n\ta.txt\n"
                                       "Please commit your changes or stash them before you switch branches.\nAborting\n");
    CHECK(m.find("error: Your local changes") == 0 && m.find("\ta.txt") != std::string::npos && m.find("Aborting") != std::string::npos);
    CHECK(SalGitErrorMessage("hint: Updates were rejected\nTo https://h/r\n ! [rejected] main -> main (fetch first)\nerror: failed to push some refs to 'https://h/r'\n") ==
          "hint: Updates were rejected\nTo https://h/r\n ! [rejected] main -> main (fetch first)\nerror: failed to push some refs to 'https://h/r'");
    CHECK(SalGitErrorMessage("CONFLICT (content): Merge conflict in a.txt\nAutomatic merge failed; fix conflicts and then commit the result.\n").find("CONFLICT (content): Merge conflict in a.txt") == 0);
    CHECK(SalGitErrorMessage("\n\n") == "");
    std::string longText(70000, 'y');
    longText += "\xC4\x8D";
    CHECK(SalGitErrorMessage(longText, 70001).size() == 70000); // never inside a character

    // O2: the graph follows only what the view lists
    {
        CSalGitGraph g(8);
        // 10,000 first-parent commits, each a merge of a commit the first-parent view never lists
        std::vector<std::string> oids;
        for (int i = 0; i <= 10000; i++)
        {
            char buf[48];
            sprintf_s(buf, "%040d", i);
            oids.push_back(buf);
        }
        for (int i = 0; i < 10000; i++)
        {
            char side[48];
            sprintf_s(side, "s%039d", i);
            g.Add(oids[i], {oids[i + 1], side}, sggmFirstParent);
        }
        int maxW = 0;
        for (size_t i = 0; i < g.RowCount(); i++)
            maxW = (std::max)(maxW, (int)g.Row(i).Width);
        CHECK(maxW < 10);
        CHECK((g.Row(0).Flags & SALGIT_ROW_MERGE) != 0); // still marked a merge
        CHECK(SalGitGraphCheck(g) == -1);
    }
    {
        // the same history with every parent: the graph of 449 (one lane per open side parent)
        CSalGitGraph g(8);
        for (int i = 0; i < 300; i++)
        {
            char a[48], b[48], s[48];
            sprintf_s(a, "%040d", i);
            sprintf_s(b, "%040d", i + 1);
            sprintf_s(s, "s%039d", i);
            g.Add(a, {b, s});
        }
        CHECK(g.Row(299).Width > 250); // what the first-parent view drew before 455
    }
    {
        // a filtered view: rows are not neighbours - no lines at all
        CSalGitGraph g(8);
        for (int i = 0; i < 50; i++)
        {
            char a[48], b[48];
            sprintf_s(a, "%040d", i * 2);
            sprintf_s(b, "%040d", i * 2 + 1);
            g.Add(a, {b}, sggmFiltered);
        }
        for (size_t i = 0; i < g.RowCount(); i++)
            CHECK(g.Row(i).Width == 1 && g.Row(i).Lane == 0);
        CHECK(g.OpenLanes().empty());
    }
    {
        // the lane cap: 5,000 hidden parents never wrap the 16-bit lane numbers
        CSalGitGraph g(8, 64);
        for (int i = 0; i < 5000; i++)
        {
            char a[48], s[48];
            sprintf_s(a, "%040d", i);
            sprintf_s(s, "h%039d", i);
            g.Add(a, {s});
        }
        int maxW = 0;
        for (size_t i = 0; i < g.RowCount(); i++)
        {
            maxW = (std::max)(maxW, (int)g.Row(i).Width);
            const CSalGitSeg* sg = g.RowSegs(i);
            for (int k = 0; k < g.Row(i).SegCount; k++)
                CHECK(sg[k].From < 64 && sg[k].To < 64);
        }
        CHECK(maxW <= 64 && g.RowCount() == 5000);
    }

    // O5: a name or subject with the RS byte (0x1e) is one field, not the end of a record
    std::string a(40, 'a'), b(40, 'b');
    std::string rec = a + '\0' + b + '\0' + "Na\x1eme" + '\0' + "e@x" + '\0' + "1" + '\0' + "C" + '\0' + "c@x" + '\0' + "2" + '\0' + "" +
                      '\0' + "sub\x1e\nject" + '\0';
    std::string rec2 = b + '\0' + "" + '\0' + "A" + '\0' + "a@x" + '\0' + "1" + '\0' + "C" + '\0' + "c@x" + '\0' + "2" + '\0' + "" +
                       '\0' + "root" + '\0';
    CSalGitLogSplitter sp;
    std::string all = rec + rec2;
    sp.Feed(all.data(), all.size());
    CSalGitLogRecord x, y, z;
    CHECK(sp.Next(&x) && sp.Next(&y) && !sp.Next(&z) && sp.Bad == 0);
    CHECK(x.Oid == a && x.AuthorName == "Na\x1eme" && x.Subject == "sub\x1e\nject" && y.Oid == b && y.Subject == "root");
    // a record Git left unterminated at the end
    CSalGitLogSplitter sp2;
    std::string unterminated = rec2.substr(0, rec2.size() - 1);
    sp2.Feed(unterminated.data(), unterminated.size());
    CHECK(!sp2.Next(&z) && sp2.Finish(&z) && z.Oid == b);
    // the stash list the same way
    std::string st = a + '\0' + "stash@{0}" + '\0' + "1700000000" + '\0' + "On main: x\x1ey" + '\0' + b + '\0' + "stash@{1}" + '\0' +
                     "1" + '\0' + "WIP" + '\0';
    std::vector<CSalGitStash> s = SalGitParseStashList(st);
    CHECK(s.size() == 2 && s[0].Message == "On main: x\x1ey" && s[1].Index == 1 && s[1].Oid == b);

    // O3, O6: the fixed configuration every command gets
    std::vector<std::string> gc = SalGitGlobalConfigArgs();
    CHECK(Git455Has(gc, "i18n.commitEncoding=UTF-8") && Git455Has(gc, "i18n.logOutputEncoding=UTF-8"));
    CHECK(Git455Has(gc, "diff.srcPrefix=a/") && Git455Has(gc, "diff.dstPrefix=b/"));
    CHECK(Git455Has(gc, "diff.noprefix=false") && Git455Has(gc, "core.quotePath=false") && Git455Has(gc, "color.ui=false"));
}

// ---------------------------------------------------------------------------- US6 operations

static void TestGitOps455()
{
    // G1: a queue of picks or reverts is an operation in progress
    CHECK(SalGitSequencerKind("pick 1234567 one\npick 89abcde two\n") == 'p');
    CHECK(SalGitSequencerKind("# comment\n\nrevert 1234567 one\n") == 'r');
    CHECK(SalGitSequencerKind("p 1234567 one\n") == 'p');
    CHECK(SalGitSequencerKind("") == 0 && SalGitSequencerKind("# only\n") == 0 && SalGitSequencerKind("exec x\n") == 0);

    // G2, G3: the dialog's pull never names a branch Git could read as a tag
    std::vector<std::string> t = SalGitDialogPullTarget("origin", "main", "origin", "main");
    CHECK(t.empty()); // the upstream: Git's own pull
    t = SalGitDialogPullTarget("origin", "main", "origin", "dev");
    CHECK(t.size() == 2 && t[0] == "origin" && t[1] == "refs/heads/dev");
    t = SalGitDialogPullTarget("origin", "main", "fork", "main");
    CHECK(t.size() == 2 && t[0] == "fork" && t[1] == "refs/heads/main");
    t = SalGitDialogPullTarget(".", "base", "", "");
    CHECK(t.empty()); // a local upstream: Git's own pull
    t = SalGitDialogPullTarget("", "", "origin", "");
    CHECK(t.size() == 1 && t[0] == "origin");
    t = SalGitDialogPullTarget("", "", "origin", "refs/heads/x");
    CHECK(t.size() == 2 && t[1] == "refs/heads/x");

    // G4: where Git pushes (449's rule; the Push dialog takes its defaults from it since 455)
    std::string rr, rb;
    CHECK(SalGitPushDest("main", "refs/remotes/fork/feature", "fork", &rr, &rb) && rr == "fork" && rb == "feature");
    CHECK(!SalGitPushDest("main", "", "", &rr, &rb));

    // G7: the remote's branch of a remote-tracking ref - through the fetch refspecs
    std::string ref;
    CHECK(SalGitRemoteBranchFromTracking("refs/remotes/origin/feat/x", {"+refs/heads/*:refs/remotes/origin/*"}, &ref) &&
          ref == "refs/heads/feat/x");
    CHECK(SalGitRemoteBranchFromTracking("refs/remotes/origin/x", {"+refs/heads/team/*:refs/remotes/origin/*"}, &ref) &&
          ref == "refs/heads/team/x"); // not refs/heads/x (449 deleted the wrong branch)
    CHECK(SalGitRemoteBranchFromTracking("refs/remotes/o/b", {"refs/heads/a:refs/remotes/o/b"}, &ref) && ref == "refs/heads/a");
    CHECK(!SalGitRemoteBranchFromTracking("refs/remotes/o/x", {"+refs/heads/*:refs/remotes/o/*", "+refs/heads/t/*:refs/remotes/o/*"}, &ref));
    CHECK(!SalGitRemoteBranchFromTracking("refs/remotes/o/x", {"+refs/heads/*:refs/remotes/other/*"}, &ref));
    CHECK(!SalGitRemoteBranchFromTracking("refs/remotes/o/x", {}, &ref));
    CHECK(SalGitRemoteBranchFromTracking("refs/remotes/o/x", {"^refs/heads/x", "+refs/heads/*:refs/remotes/o/*"}, &ref) &&
          ref == "refs/heads/x");

    // G8: a typed name is looked up as a branch first - "main" is never a detached checkout
    std::vector<std::string> c = SalGitTypedRefCandidates("main");
    CHECK(c.size() == 3 && c[0] == "refs/heads/main" && c[1] == "refs/remotes/main" && c[2] == "refs/tags/main");
    c = SalGitTypedRefCandidates("origin/feat/x");
    CHECK(c.size() == 3 && c[0] == "refs/heads/origin/feat/x" && c[1] == "refs/remotes/origin/feat/x");
    CHECK(SalGitTypedRefCandidates("HEAD~2").empty());
    CHECK(SalGitTypedRefCandidates("main^").empty());
    CHECK(SalGitTypedRefCandidates("a..b").empty());
    CHECK(SalGitTypedRefCandidates("main@{1}").empty());
    CHECK(SalGitTypedRefCandidates("-f").empty());
    CHECK(SalGitTypedRefCandidates("").empty());
    CHECK(SalGitTypedRefCandidates("refs/heads/x").empty());
    CHECK(SalGitTypedRefCandidates("v1:path").empty());
}

// ---------------------------------------------------------------------------- US7 integration

static void TestGitIntegration455()
{
    // H1: the top level in the spelling the folder was opened from
    CHECK(SalGitPanelTop(L"S:\\sub\\dir", L"sub/dir/") == L"S:\\");
    CHECK(SalGitPanelTop(L"S:\\Repo\\Sub", L"sub/") == L"S:\\Repo");
    CHECK(SalGitPanelTop(L"S:\\Repo\\", L"") == L"S:\\Repo");
    CHECK(SalGitPanelTop(L"\\\\srv\\share\\r\\a", L"a/") == L"\\\\srv\\share\\r");
    CHECK(SalGitPanelTop(L"S:\\Repo\\xsub", L"sub/") == L""); // whole components only
    CHECK(SalGitPanelTop(L"S:\\Repo", L"sub/") == L"");

    // H2: safe.directory is not added twice
    CHECK(SalGitHasPathValue({"C:/Work/Repo", "*"}, "c:\\work\\repo\\"));
    CHECK(!SalGitHasPathValue({"C:/Work/Repo2"}, "C:/Work/Repo"));
    CHECK(!SalGitHasPathValue({}, "C:/x"));

    // H3: one folder per request
    CHECK(SalGitTempFolderName(L"tcgit", 12, 1) == L"tcgit-12-1");
    CHECK(SalGitTempFolderName(L"tcgit", 12, 1) != SalGitTempFolderName(L"tcgit", 12, 2));

    // H5: one recent entry per path, also with another identity
    CHECK(SalGitRecentSame("id1", L"C:\\R", "id2", L"c:\\r"));
    CHECK(SalGitRecentSame("id1", L"C:\\R", "id1", L"D:\\other"));
    CHECK(!SalGitRecentSame("id1", L"C:\\R", "id2", L"C:\\R2"));
    CHECK(SalGitRecentSame("", L"C:\\\x10C\\x", "", L"C:\\\x10D\\x")); // (the file system's case rule: Č / č)
    std::vector<int> keep = SalGitDedupeRecent({{"id1", L"C:\\R"}, {"id2", L"c:\\r"}, {"id3", L"C:\\Q"}, {"id3", L"C:\\Q2"}});
    CHECK(keep.size() == 2 && keep[0] == 0 && keep[1] == 2);
}

// a disabled toolbar icon (maintainer's request 2026-12-07): only the outline layer is drawn
struct CGit455Shape
{
    unsigned char flags;
    CGit455Shape* next;
};

static int Git455Covered(const char* svgText, bool outlineOnly, int x, int y)
{
    std::string svg(svgText); // nsvgParse changes the text
    NSVGimage* img = nsvgParse(&svg[0], "px", 96.0f);
    if (img == NULL)
        return -1;
    if (outlineOnly)
        SalSvgKeepOutlineOnly(img->shapes, NSVG_FLAGS_VISIBLE);
    unsigned char px[24 * 24 * 4] = {};
    NSVGrasterizer* rast = nsvgCreateRasterizer();
    nsvgRasterize(rast, img, 0, 0, 1.0f, px, 24, 24, 24 * 4);
    nsvgDeleteRasterizer(rast);
    nsvgDelete(img);
    return px[4 * (y * 24 + x) + 3]; // alpha
}

static void TestGitDisabledIcon455()
{
    // the list rule: every shape but the last is hidden; the last one keeps its flags
    CGit455Shape c = {0x01 | 0x02, nullptr}, b = {0x01, &c}, a = {0x01 | 0x04, &b};
    CHECK(SalSvgKeepOutlineOnly(&a, 0x01) == 2);
    CHECK(a.flags == 0x04 && b.flags == 0 && c.flags == (0x01 | 0x02));
    CHECK(SalSvgKeepOutlineOnly(&a, 0x01) == 0); // (again: nothing more to hide)
    CGit455Shape one = {0x01, nullptr};
    CHECK(SalSvgKeepOutlineOnly(&one, 0x01) == 0 && one.flags == 0x01); // a one-layer icon stays whole
    CHECK(SalSvgKeepOutlineOnly((CGit455Shape*)nullptr, 0x01) == 0);

    // the generator's two layers (gen_fluent_git.py): a duotone icon = the filled glyph as a tint,
    // then the outline (a ring here); disabled, the inside of the ring is no longer covered
    const char* duo = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"24\" height=\"24\" viewBox=\"0 0 24 24\">"
                      "<g fill=\"#D3F1D0\"><path d=\"M12 2a10 10 0 1 1 0 20 10 10 0 0 1 0-20\"/></g>"
                      "<g fill=\"#107C10\"><path d=\"M12 2a10 10 0 1 1 0 20 10 10 0 0 1 0-20m0 1.5a8.5 8.5 0 1 0 0 17 8.5 8.5 0 0 0 0-17\"/></g></svg>";
    CHECK(Git455Covered(duo, false, 12, 12) == 255); // enabled: the tint fills the inside
    CHECK(Git455Covered(duo, true, 12, 12) == 0);    // disabled: no blob
    CHECK(Git455Covered(duo, true, 12, 2) > 128);    // the ring itself stays (y 2..3.5)
    CHECK(Git455Covered(duo, true, 2, 12) > 128);
    // an outline-only role gets a halo: the outline stroked 1.5 px wider in the background colour;
    // disabled, the line is as thin as the outline (a pixel just outside the ring is not covered)
    const char* halo = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"24\" height=\"24\" viewBox=\"0 0 24 24\">"
                       "<g fill=\"#FFFFFF\" stroke=\"#FFFFFF\" stroke-width=\"1.5\" stroke-linejoin=\"round\"><path d=\"M4 11h16v2H4z\"/></g>"
                       "<g fill=\"#0F6CBD\"><path d=\"M4 11h16v2H4z\"/></g></svg>";
    CHECK(Git455Covered(halo, false, 12, 10) > 128); // enabled: the halo widens the bar (y 10.25..13.75)
    CHECK(Git455Covered(halo, true, 12, 10) == 0);   // disabled: the bar alone (y 11..13)
    CHECK(Git455Covered(halo, true, 12, 11) == 255 && Git455Covered(halo, true, 12, 12) == 255);
}

// review round 4 (C-F1): a partial patch of a file without a final newline never puts the "no
// newline" marker after a line that is not the last of its side - `git apply` joined it with the
// next line ("a\nb" -> "a\nB\nc": staging only "+B" wrote "a\nbB\n" into the index)
static std::string Git455PatchBody(const std::string& p)
{
    size_t at = p.find("@@ ");
    return at == std::string::npos ? std::string() : p.substr(at);
}

static void TestGitPartialNoEol455()
{
    const std::string nl = "\\ No newline at end of file\n";
    const std::string head = "diff --git a/f.txt b/f.txt\nindex 0a207c0..36ef1ba 100644\n--- a/f.txt\n+++ b/f.txt\n";
    // "a\nb" (no newline) -> "a\nB\nc" (no newline)
    CSalGitDiff d = SalGitParseUnifiedDiff(head + "@@ -1,2 +1,3 @@\n a\n-b\n" + nl + "+B\n+c\n" + nl);
    CHECK(d.Valid && d.Hunks.size() == 1 && d.Hunks[0].Lines.size() == 4);
    if (d.Hunks.size() != 1 || d.Hunks[0].Lines.size() != 4)
        return;
    auto one = [&](int line)
    {
        CSalGitLineSel s = SalGitSelectNone(d);
        s[0][line] = true;
        return s;
    };
    // stage "+B" only: "b" keeps its place, gets its newline (as a removal and an addition), "B" follows
    CHECK(Git455PatchBody(SalGitBuildPartialPatch(d, one(2), sgpmStage)) == "@@ -1,2 +1,3 @@\n a\n-b\n" + nl + "+b\n+B\n");
    // stage "+c" only: the result ends with "c" without a newline, "b" has one
    CHECK(Git455PatchBody(SalGitBuildPartialPatch(d, one(3), sgpmStage)) == "@@ -1,2 +1,3 @@\n a\n-b\n" + nl + "+b\n+c\n" + nl);
    // discard "-b" only (reverse, onto the work tree "a\nB\nc"): "b" comes back on its own line
    CHECK(Git455PatchBody(SalGitBuildPartialPatch(d, one(1), sgpmDiscard)) == "@@ -1,4 +1,3 @@\n a\n-b\n B\n c\n" + nl);
    // the whole hunk is Git's own diff, unchanged
    CHECK(Git455PatchBody(SalGitBuildPartialPatch(d, SalGitSelectHunk(d, 0), sgpmStage)) == "@@ -1,2 +1,3 @@\n a\n-b\n" + nl + "+B\n+c\n" + nl);
    // no marker ever follows a line that has another line of its side after it
    for (int line = 0; line < 4; line++)
        for (CSalGitPatchMode m : {sgpmStage, sgpmUnstage, sgpmDiscard})
        {
            std::string body = Git455PatchBody(SalGitBuildPartialPatch(d, one(line), m));
            std::vector<std::string> ls = SalGitSplit(body, '\n');
            for (size_t k = 1; k + 1 < ls.size(); k++)
                if (ls[k].compare(0, 2, "\\ ") == 0)
                {
                    char side = ls[k - 1].empty() ? '?' : ls[k - 1][0];
                    for (size_t r = k + 1; r < ls.size(); r++)
                        if (!ls[r].empty() && ls[r][0] != '\\')
                            CHECK(!(ls[r][0] == ' ' || ls[r][0] == side || side == ' '));
                }
        }
    // "x" (no newline) -> "x\ny\n": discard "-x" only keeps "x" a line of its own
    CSalGitDiff d2 = SalGitParseUnifiedDiff(head + "@@ -1 +1,2 @@\n-x\n" + nl + "+x\n+y\n");
    CHECK(d2.Valid && d2.Hunks.size() == 1);
    if (d2.Hunks.size() == 1 && d2.Hunks[0].Lines.size() == 3)
    {
        CSalGitLineSel s = SalGitSelectNone(d2);
        s[0][0] = true;
        CHECK(Git455PatchBody(SalGitBuildPartialPatch(d2, s, sgpmDiscard)) == "@@ -1,3 +1,2 @@\n-x\n x\n y\n");
        CSalGitLineSel s2 = SalGitSelectNone(d2);
        s2[0][2] = true; // stage "+y" only: "x" gets its newline, then "y"
        CHECK(Git455PatchBody(SalGitBuildPartialPatch(d2, s2, sgpmStage)) == "@@ -1,1 +1,2 @@\n-x\n" + nl + "+x\n+y\n");
    }
}

// review round 4 (F-F1): a tab's commands never discover a repository above its top level
static void TestGitCeiling455()
{
    CHECK(SalGitCeilingOf(L"C:\\Users\\me\\repo") == L"C:\\Users\\me");
    CHECK(SalGitCeilingOf(L"C:\\Users\\me\\repo\\") == L"C:\\Users\\me");
    CHECK(SalGitCeilingOf(L"C:\\repo") == L"C:\\");
    CHECK(SalGitCeilingOf(L"C:\\") == L"");            // a drive root: nothing above
    CHECK(SalGitCeilingOf(L"\\\\srv\\share\\r") == L"\\\\srv\\share");
    CHECK(SalGitCeilingOf(L"\\\\srv\\share") == L""); // a share root
    CHECK(SalGitCeilingOf(L"repo") == L"");           // not absolute
    CHECK(SalGitCeilingOf(L"") == L"");
    CHECK(SalGitCeilingOf(L"D:\\W\\\x10C\\r") == L"D:\\W\\\x10C"); // (UTF-16 names unchanged)
}

// review round 4 (D-F1): a configuration with includes is scanned again (Open Safely)
static void TestGitFindingsInclude455()
{
    std::vector<CSalGitTrustFinding> f(1);
    f[0].Key = "core.fsmonitor";
    CHECK(!SalGitFindingsInclude(f));
    f[0].Key = "includeIf.onbranch:evil.path";
    CHECK(SalGitFindingsInclude(f));
    f[0].Key = "include.path";
    CHECK(SalGitFindingsInclude(f));
    f[0].Key = "includeif.gitdir:x.condition"; // (no such key - not a path)
    CHECK(!SalGitFindingsInclude(f));
    CHECK(!SalGitFindingsInclude(std::vector<CSalGitTrustFinding>()));
}

// review round 4 (D-F6): a listed path never leaves the work tree
static void TestGitContainedPath455()
{
    CHECK(SalGitIsContainedRelPath("a.txt"));
    CHECK(SalGitIsContainedRelPath("dir/sub/a.txt"));
    CHECK(SalGitIsContainedRelPath("..a/b..c/.x")); // (dots inside a name are fine)
    CHECK(SalGitIsContainedRelPath("d/")); // (a folder Git lists with its slash)
    CHECK(!SalGitIsContainedRelPath(""));
    CHECK(!SalGitIsContainedRelPath("../evil.bat"));
    CHECK(!SalGitIsContainedRelPath("a/../../x"));
    CHECK(!SalGitIsContainedRelPath("a\\..\\..\\x"));
    CHECK(!SalGitIsContainedRelPath("./a"));
    CHECK(!SalGitIsContainedRelPath(".."));
    CHECK(!SalGitIsContainedRelPath("/etc/x"));
    CHECK(!SalGitIsContainedRelPath("\\\\srv\\s\\x"));
    CHECK(!SalGitIsContainedRelPath("C:x"));
    CHECK(!SalGitIsContainedRelPath("a.txt:stream"));
}

// review round 4 (C-F2): a diff is limited by its lines too
static void TestGitTooManyLines455()
{
    CHECK(!SalGitTooManyLines("", 0));
    CHECK(!SalGitTooManyLines("a\nb\n", 2));
    CHECK(SalGitTooManyLines("a\nb\nc\n", 2));
    CHECK(!SalGitTooManyLines("a\nb\nc", 2)); // (two line ends)
    std::string big(SALGIT_DIFF_MAX_LINES + 1, '\n');
    CHECK(SalGitTooManyLines(big, SALGIT_DIFF_MAX_LINES));
    big.pop_back();
    CHECK(!SalGitTooManyLines(big, SALGIT_DIFF_MAX_LINES));
}

static void TestGit455()
{
    TestGitDisabledIcon455();
    TestGitTooManyLines455();
    TestGitContainedPath455();
    TestGitFindingsInclude455();
    TestGitCeiling455();
    TestGitPartialNoEol455();
    TestGitTrust455();
    TestGitData455();
    TestGitTarget455();
    TestGitLifetime455();
    TestGitOutput455();
    TestGitOps455();
    TestGitIntegration455();
}
