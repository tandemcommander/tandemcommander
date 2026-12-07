// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// git449_tests.inc - feature 449 (Git Client): saltests of the pure rules in src/common/salgit*.h.
// Included by saltests.cpp after the CHECK macro.

#include "salgitparse.h"
#include "salgitgraph.h"
#include "salgitpatch.h"
#include "salgitrules.h"
#include "salplugreq111.h"

static std::string Git449Z(std::initializer_list<const char*> parts)
{
    std::string s;
    for (const char* p : parts)
    {
        s += p;
        s += '\0';
    }
    return s;
}

static void TestGitQuoteAndVersion449()
{
    CHECK(SalGitQuoteArg(L"abc") == L"abc");
    CHECK(SalGitQuoteArg(L"") == L"\"\"");
    CHECK(SalGitQuoteArg(L"a b") == L"\"a b\"");
    CHECK(SalGitQuoteArg(L"a\"b") == L"\"a\\\"b\"");
    CHECK(SalGitQuoteArg(L"C:\\dir with space\\") == L"\"C:\\dir with space\\\\\"");
    CHECK(SalGitQuoteArg(L"C:\\a\\b") == L"C:\\a\\b"); // no quoting needed: backslashes stay single
    CHECK(SalGitQuoteArg(L"x\\\"y z") == L"\"x\\\\\\\"y z\"");

    CSalGitVersion v = SalGitParseVersion("git version 2.51.1.windows.1\n");
    CHECK(v.Valid && v.Major == 2 && v.Minor == 51 && v.Patch == 1 && v.Text == "2.51.1.windows.1");
    CHECK(SalGitVersionAtLeast(v, 2, 41, 0) && SalGitVersionAtLeast(v, 2, 45, 1));
    v = SalGitParseVersion("git version 2.40.9\n");
    CHECK(v.Valid && !SalGitVersionAtLeast(v, SALGIT_MIN_MAJOR, SALGIT_MIN_MINOR, 0));
    v = SalGitParseVersion("git version 2.45.0");
    CHECK(SalGitVersionAtLeast(v, 2, 41, 0) && !SalGitVersionAtLeast(v, SALGIT_SAFE_MAJOR, SALGIT_SAFE_MINOR, SALGIT_SAFE_PATCH));
    CHECK(!SalGitParseVersion("bash: git: command not found").Valid);
    CHECK(!SalGitVersionAtLeast(CSalGitVersion(), 1, 0, 0));
    CSalGitVersion l = SalGitParseLfsVersion("git-lfs/3.7.1 (GitHub; windows amd64; go 1.25.1; git b84b3384)\n");
    CHECK(l.Valid && l.Major == 3 && l.Minor == 7 && l.Patch == 1);
    CHECK(!SalGitParseLfsVersion("git: 'lfs' is not a git command.").Valid);
}

static void TestGitRevParse449()
{
    CSalGitRevParse r = SalGitParseRevParse("C:/r/.git\nC:/r/.git\ntrue\nfalse\nfalse\nfalse\n", "C:/r\n");
    CHECK(r.Valid && r.TopLevel == "C:/r" && r.InsideWorkTree && !r.Bare && r.SuperProject.empty());
    r = SalGitParseRevParse("C:/r/.git/modules/s\nC:/r/.git/modules/s\ntrue\nfalse\nfalse\nfalse\n", "C:/r/s\nC:/r\n");
    CHECK(r.Valid && r.TopLevel == "C:/r/s" && r.SuperProject == "C:/r");
    r = SalGitParseRevParse("C:/b.git\nC:/b.git\nfalse\ntrue\ntrue\nfalse\n", "");
    CHECK(r.Valid && r.Bare && !r.InsideWorkTree && r.TopLevel.empty());
    r = SalGitParseRevParse("C:/r/.git\nC:/r/.git\ntrue\nfalse\nfalse\n", "C:/r\n"); // one line missing
    CHECK(!r.Valid);
    r = SalGitParseRevParse("C:/r/.git\nC:/r/.git\ntrue\nfalse\nfalse\nfalse\n", ""); // no top level
    CHECK(!r.Valid);
    r = SalGitParseRevParse("C:/r/.git\r\nC:/r/.git\r\ntrue\r\nfalse\r\nfalse\r\ntrue\r\n", "C:/r\r\n");
    CHECK(r.Valid && r.Shallow && r.TopLevel == "C:/r");
    CHECK(SalGitToWindowsPath("C:/a/b") == "C:\\a\\b");
    CHECK(SalGitToWindowsPath("//srv/share/r") == "\\\\srv\\share\\r");
    CHECK(SalGitToGitPath("C:\\a\\b") == "C:/a/b");
}

static void TestGitConfigAndRefs449()
{
    std::vector<CSalGitConfigEntry> c = SalGitParseConfigZ(Git449Z({"core.bare\nfalse", "core.fsmonitor\ntrue", "a.novalue", "x.y\nmulti\nline"}));
    CHECK(c.size() == 4);
    CHECK(c.size() == 4 && c[0].Key == "core.bare" && c[0].Value == "false" && c[2].Key == "a.novalue" && !c[2].HasValue);
    CHECK(c.size() == 4 && c[3].Value == "multi\nline");

    std::string o1(40, 'a'), o2(40, 'b'), o3(40, 'c');
    std::string refs;
    auto rec = [&](std::initializer_list<std::string> f)
    {
        size_t k = 0;
        for (auto& s : f)
        {
            refs += s;
            if (++k < f.size())
                refs += '\0';
        }
        refs += "\x1e\n";
    };
    rec({o1, "refs/heads/main", "commit", "", "refs/remotes/origin/main", "*", "ahead 2, behind 1", ""});
    rec({o2, "refs/heads/feature/x", "commit", "", "", " ", "", ""});
    rec({o1, "refs/remotes/origin/main", "commit", "", "", " ", "", ""});
    rec({o1, "refs/remotes/origin/HEAD", "commit", "", "", " ", "", "refs/remotes/origin/main"});
    rec({o3, "refs/tags/v1.0", "tag", o2, "", " ", "", ""});
    rec({o2, "refs/tags/light", "commit", "", "", " ", "", ""});
    rec({o3, "refs/stash", "commit", "", "", " ", "", ""});
    rec({o3, "refs/tandem/safety/20261203T101500Z-1", "commit", "", "", " ", "", ""});
    rec({o1, "refs/heads/gone", "commit", "", "refs/remotes/origin/gone", " ", "gone", ""});
    rec({"nothex", "refs/heads/bad", "commit", "", "", " ", "", ""});
    std::vector<CSalGitRef> r = SalGitParseRefs(refs);
    CHECK(r.size() == 8); // the safety ref and the malformed record are skipped
    if (r.size() == 8)
    {
        CHECK(r[0].Kind == sgrkLocal && r[0].Name == "main" && r[0].IsHead && r[0].Ahead == 2 && r[0].Behind == 1);
        CHECK(r[0].Upstream == "refs/remotes/origin/main");
        CHECK(r[1].Name == "feature/x" && !r[1].IsHead && r[1].Ahead == 0);
        CHECK(r[2].Kind == sgrkRemote && r[2].Name == "origin/main" && !SalGitIsRemoteHeadRef(r[2]));
        CHECK(SalGitIsRemoteHeadRef(r[3]) && r[3].SymRef == "refs/remotes/origin/main");
        CHECK(r[4].Kind == sgrkTag && r[4].Annotated && r[4].Target == o2 && r[4].Oid == o3);
        CHECK(r[5].Kind == sgrkTag && !r[5].Annotated && r[5].Target == o2);
        CHECK(r[6].Kind == sgrkStash);
        CHECK(r[7].UpstreamGone && r[7].Ahead == 0);
    }
    int a, b;
    bool g;
    SalGitParseTrack("behind 7", &a, &b, &g);
    CHECK(a == 0 && b == 7 && !g);

    // (455 O5: `stash list -z`, each field NUL-terminated)
    std::string st = o1 + std::string(1, '\0') + "stash@{0}" + std::string(1, '\0') + "1700000000" + std::string(1, '\0') +
                     "WIP on main: abc" + std::string(1, '\0') + o2 + std::string(1, '\0') + "stash@{1}" + std::string(1, '\0') +
                     "1690000000" + std::string(1, '\0') + "On x: msg" + std::string(1, '\0');
    std::vector<CSalGitStash> s = SalGitParseStashList(st);
    CHECK(s.size() == 2 && s[0].Index == 0 && s[1].Index == 1 && s[1].Message == "On x: msg" && s[0].Time == 1700000000);
}

static void TestGitStatus449()
{
    std::string o(40, '0');
    std::string out = Git449Z({"# branch.oid "
                               "1234567890123456789012345678901234567890",
                               "# branch.head main",
                               "# branch.upstream origin/main", "# branch.ab +3 -2",
                               "1 M. N... 100644 100644 100644 aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa src/a b.cpp",
                               "1 .M N... 100644 100644 100644 aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa -lead",
                               "1 MM N... 100644 100644 100755 aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa both[1]*.txt",
                               "2 R. N... 100644 100644 100644 aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa R95 new name.txt",
                               "old name.txt",
                               "u UU N... 100644 100644 100644 100644 aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa conflict.c",
                               "1 .M S.M. 160000 160000 160000 aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa lib/sub",
                               "? \xC4\x8D"
                               "ervena.txt",
                               "! build/out.o", "1 X"});
    CSalGitStatus s = SalGitParseStatusV2(out);
    CHECK(s.Valid && s.BranchHead == "main" && s.Upstream == "origin/main" && s.HasAb && s.Ahead == 3 && s.Behind == 2);
    CHECK(s.Entries.size() == 8);
    if (s.Entries.size() == 8)
    {
        CHECK(s.Entries[0].Path == "src/a b.cpp" && s.Entries[0].IsStaged() && !s.Entries[0].IsUnstaged());
        CHECK(s.Entries[1].Path == "-lead" && !s.Entries[1].IsStaged() && s.Entries[1].IsUnstaged());
        CHECK(s.Entries[2].Path == "both[1]*.txt" && s.Entries[2].IsStaged() && s.Entries[2].IsUnstaged() &&
              s.Entries[2].ModeWorktree == "100755");
        CHECK(s.Entries[3].Kind == sgskRenamed && s.Entries[3].Path == "new name.txt" && s.Entries[3].OrigPath == "old name.txt" &&
              s.Entries[3].Score == 95);
        CHECK(s.Entries[4].Kind == sgskUnmerged && s.Entries[4].Conflict == "UU" && s.Entries[4].Path == "conflict.c" &&
              !s.Entries[4].IsStaged() && !s.Entries[4].IsUnstaged());
        CHECK(s.Entries[5].IsSubmodule() && s.Entries[5].Path == "lib/sub");
        CHECK(s.Entries[6].Kind == sgskUntracked && s.Entries[6].Path == "\xC4\x8D"
                                                                         "ervena.txt" &&
              s.Entries[6].IsUnstaged());
        CHECK(s.Entries[7].Kind == sgskIgnored && !s.Entries[7].IsUnstaged());
    }
    CSalGitStatus u = SalGitParseStatusV2(Git449Z({"# branch.oid (initial)", "# branch.head main"}));
    CHECK(u.Valid && u.BranchOid == "(initial)" && u.Entries.empty() && !u.HasAb);
    CSalGitStatus d = SalGitParseStatusV2(Git449Z({"# branch.oid 1234567890123456789012345678901234567890", "# branch.head (detached)"}));
    CHECK(d.BranchHead == "(detached)");
    int l, r;
    CHECK(SalGitParseLeftRight("3\t5\n", &l, &r) && l == 3 && r == 5);
    CHECK(!SalGitParseLeftRight("fatal: bad revision", &l, &r));
}

static void TestGitLog449()
{
    std::string a(40, 'a'), b(40, 'b'), c(40, 'c');
    std::string rec1 = a + '\0' + b + " " + c + '\0' + "Pavel S" + '\0' + "p@x" + '\0' + "1700000000" + '\0' + "Comm" + '\0' +
                       "c@x" + '\0' + "1700000100" + '\0' + "HEAD -> refs/heads/main, refs/remotes/origin/main, tag: refs/tags/v1" +
                       '\0' + "Merge \xC4\x8D subject" + '\0';
    std::string rec2 = b + '\0' + "" + '\0' + "A" + '\0' + "a@x" + '\0' + "1" + '\0' + "C" + '\0' + "c@x" + '\0' + "2" + '\0' + "" +
                       '\0' + "root" + '\0';
    // (455 O5: `git log -z` - ten NUL-terminated fields per record; a record whose first field is
    // not an object id is counted as bad)
    std::string bad = std::string("garbage") + std::string(10, '\0');
    std::string all = rec1 + bad + rec2;
    // feed in every possible split position: the splitter must give the same two records
    for (size_t cut = 0; cut <= all.size(); cut += 7)
    {
        CSalGitLogSplitter sp;
        sp.Feed(all.data(), cut);
        std::vector<CSalGitLogRecord> got;
        CSalGitLogRecord x;
        while (sp.Next(&x))
            got.push_back(x);
        sp.Feed(all.data() + cut, all.size() - cut);
        while (sp.Next(&x))
            got.push_back(x);
        CHECK(got.size() == 2 && sp.Bad == 1);
        if (got.size() == 2)
        {
            CHECK(got[0].Oid == a && got[0].Parents.size() == 2 && got[0].Parents[1] == c && got[0].AuthorName == "Pavel S");
            CHECK(got[0].AuthorTime == 1700000000 && got[0].CommitTime == 1700000100 && got[0].Subject == "Merge \xC4\x8D subject");
            CHECK(got[1].Oid == b && got[1].Parents.empty() && got[1].Subject == "root");
        }
    }
    CSalGitDecoration d = SalGitParseDecorations("HEAD -> refs/heads/main, refs/remotes/origin/main, refs/remotes/origin/HEAD, tag: refs/tags/v1, refs/heads/dev, refs/stash");
    CHECK(d.Head && d.HeadBranch == "refs/heads/main" && d.Refs.size() == 6);
    std::vector<std::pair<std::string, std::string>> ups = {{"refs/heads/main", "refs/remotes/origin/main"}, {"refs/heads/dev", "refs/remotes/origin/dev"}};
    std::vector<CSalGitBadge> bs = SalGitBadges(d, ups);
    // main (current, synced with origin/main), dev (local), v1 (tag), stash; origin/main merged, origin/HEAD hidden
    CHECK(bs.size() == 4);
    if (bs.size() == 4)
    {
        CHECK(bs[0].Kind == sgbkHeadBranch && bs[0].Text == "main" && bs[0].Synced);
        CHECK(bs[1].Kind == sgbkLocal && bs[1].Text == "dev" && !bs[1].Synced);
        CHECK(bs[2].Kind == sgbkTag && bs[2].Text == "v1");
        CHECK(bs[3].Kind == sgbkStash);
    }
    CSalGitDecoration det = SalGitParseDecorations("HEAD, refs/remotes/origin/x");
    bs = SalGitBadges(det, ups);
    CHECK(bs.size() == 2 && bs[0].Kind == sgbkDetached && bs[1].Kind == sgbkRemote && bs[1].Text == "origin/x");
    CHECK(SalGitParseDecorations("").Refs.empty());

    CSalGitShowRecord sr;
    std::string show = a + '\0' + b + '\0' + "N" + '\0' + "n@x" + '\0' + "2026-12-03T10:00:00+01:00" + '\0' + "C" + '\0' + "c@x" +
                       '\0' + "2026-12-03T10:00:00+01:00" + '\0' + "" + '\0' + "Subject\n\nBody line\n";
    CHECK(SalGitParseShowRecord(show, &sr) && sr.Oid == a && sr.Parents.size() == 1 && sr.Body == "Subject\n\nBody line");
    CHECK(!SalGitParseShowRecord("short", &sr));

    std::vector<CSalGitChange> ch = SalGitParseNameStatusZ(Git449Z({"M", "a.txt", "R087", "old/x.c", "new/x.c", "A", "b c.txt", "D", "-dash", "C100", "s", "t"}));
    CHECK(ch.size() == 5);
    if (ch.size() == 5)
    {
        CHECK(ch[0].Status == 'M' && ch[0].Path == "a.txt");
        CHECK(ch[1].Status == 'R' && ch[1].Score == 87 && ch[1].OrigPath == "old/x.c" && ch[1].Path == "new/x.c");
        CHECK(ch[2].Path == "b c.txt" && ch[3].Path == "-dash" && ch[4].Status == 'C' && ch[4].OrigPath == "s");
    }
    CHECK(SalGitParseNameStatusZ(Git449Z({"R100", "only-one"})).empty()); // a cut rename is dropped
    std::vector<CSalGitChange> withId = SalGitParseNameStatusZ(a + "\n" + std::string(1, '\0') + Git449Z({"M", "f"}));
    CHECK(withId.size() == 1 && withId[0].Path == "f");
}

static void TestGitProgressAndUrls449()
{
    CSalGitProgress p = SalGitParseProgress("Receiving objects:  45% (450/1000), 1.20 MiB | 2.00 MiB/s");
    CHECK(p.Valid && p.Phase == "Receiving objects" && p.Percent == 45 && p.Detail == "(450/1000), 1.20 MiB | 2.00 MiB/s");
    p = SalGitParseProgress("remote: Counting objects: 100% (12/12), done.");
    CHECK(p.Valid && p.Phase == "Counting objects" && p.Percent == 100);
    p = SalGitParseProgress("Cloning into 'x'...");
    CHECK(!p.Valid);
    p = SalGitParseProgress("Enumerating objects: 5, done.");
    CHECK(p.Valid && p.Percent == -1 && p.Detail == "5, done.");

    CHECK(SalGitUrlHasPassword("https://user:secret@host/r.git"));
    CHECK(!SalGitUrlHasPassword("https://user@host/r.git"));
    CHECK(!SalGitUrlHasPassword("git@host:r.git"));
    CHECK(!SalGitUrlHasPassword("https://host/path:with@colon"));
    CHECK(SalGitUrlWithoutPassword("https://user:secret@host/r.git") == "https://user@host/r.git");
    CHECK(SalGitUrlWithoutPassword("https://host/r.git") == "https://host/r.git");
    // (455 S5: the whole user-info of an http(s) address is hidden - a token is often the user name)
    CHECK(SalGitRedact("fatal: unable to access 'https://u:p4ss@github.com/x/y.git/': 403") ==
          "fatal: unable to access 'https://***@github.com/x/y.git/': 403");
    CHECK(SalGitRedact("git clone https://tok@h/r http://a:b@c d") == "git clone https://***@h/r http://***@c d");
    CHECK(SalGitRedact("ssh://u:pw@h/r") == "ssh://u:***@h/r");
    CHECK(SalGitRedact("no urls here") == "no urls here");
}

// a deterministic DAG generator for the graph checks
static void Git449RandomDag(int n, unsigned seed, std::vector<std::string>* oids, std::vector<std::vector<std::string>>* parents)
{
    auto rnd = [&]()
    {
        seed = seed * 1103515245u + 12345u;
        return (seed >> 16) & 0x7fff;
    };
    oids->clear();
    parents->clear();
    for (int i = 0; i < n; i++)
    {
        char b[48];
        snprintf(b, sizeof(b), "%040x", i + 1);
        oids->push_back(b);
    }
    // commit i (display order, newest first) has parents among i+1..i+40
    for (int i = 0; i < n; i++)
    {
        std::vector<std::string> p;
        if (i < n - 1 && rnd() % 97 != 0)
        {
            int np = rnd() % 10 == 0 ? 2 : 1;
            if (rnd() % 500 == 0)
                np = 3; // octopus
            for (int k = 0; k < np; k++)
            {
                int j = i + 1 + (int)(rnd() % 40);
                if (j >= n)
                    j = n - 1;
                if (std::find(p.begin(), p.end(), (*oids)[j]) == p.end())
                    p.push_back((*oids)[j]);
            }
        }
        parents->push_back(p);
    }
}

static void TestGitGraph449()
{
    auto oid = [](int i)
    {
        char b[48];
        snprintf(b, sizeof(b), "%040x", i);
        return std::string(b);
    };
    { // linear
        CSalGitGraph g;
        for (int i = 1; i <= 5; i++)
            g.Add(oid(i), i < 5 ? std::vector<std::string>{oid(i + 1)} : std::vector<std::string>{});
        CHECK(g.RowCount() == 5 && SalGitGraphCheck(g) == -1);
        bool allLane0 = true;
        for (size_t r = 0; r < g.RowCount(); r++)
            if (g.Row(r).Lane != 0 || g.Row(r).Width != 1)
                allLane0 = false;
        CHECK(allLane0);
        CHECK((g.Row(0).Flags & SALGIT_ROW_TIP) && (g.Row(4).Flags & SALGIT_ROW_ROOT));
        CHECK(g.Finish() == 0);
        CHECK(g.RowOf(oid(3)) == 2 && g.RowOf(oid(99)) == -1);
    }
    { // branch and merge: 1 = merge(2, 3); 2 -> 4; 3 -> 4; 4 root
        CSalGitGraph g;
        g.Add(oid(1), {oid(2), oid(3)});
        g.Add(oid(2), {oid(4)});
        g.Add(oid(3), {oid(4)});
        g.Add(oid(4), {});
        CHECK(SalGitGraphCheck(g) == -1);
        CHECK(g.Row(0).Flags & SALGIT_ROW_MERGE);
        CHECK(g.Row(1).Lane == 0 && g.Row(2).Lane == 1 && g.Row(3).Lane == 0);
        // the second lane has its own colour, different from lane 0's
        CHECK(g.Row(2).Color != g.Row(1).Color);
        CHECK(g.OpenLanes().empty());
    }
    { // two tips with a common parent (fork seen from above), plus a criss-cross
        CSalGitGraph g;
        g.Add(oid(1), {oid(3)});
        g.Add(oid(2), {oid(3)});
        g.Add(oid(3), {oid(4), oid(5)});
        g.Add(oid(4), {oid(5), oid(6)});
        g.Add(oid(5), {oid(6)});
        g.Add(oid(6), {});
        CHECK(SalGitGraphCheck(g) == -1);
        CHECK(g.Row(1).Flags & SALGIT_ROW_TIP);
    }
    { // octopus and multiple roots
        CSalGitGraph g;
        g.Add(oid(1), {oid(2), oid(3), oid(4)});
        g.Add(oid(2), {});
        g.Add(oid(3), {});
        g.Add(oid(4), {});
        CHECK(SalGitGraphCheck(g) == -1 && g.Row(0).Width == 3);
    }
    { // shallow boundary / capped: parents never loaded stay open
        CSalGitGraph g;
        g.Add(oid(1), {oid(2)});
        g.Add(oid(2), {oid(9)});
        CHECK(SalGitGraphCheck(g) == -1 && g.Finish() == 1 && (g.Row(1).Flags & SALGIT_ROW_CONTINUES));
    }
    { // randomized 100,000 commits (SC-007): continuity and colour invariants, adjacent colours
        std::vector<std::string> oids;
        std::vector<std::vector<std::string>> parents;
        Git449RandomDag(100000, 449, &oids, &parents);
        CSalGitGraph g;
        for (size_t i = 0; i < oids.size(); i++)
            g.Add(oids[i], parents[i]);
        CHECK(g.RowCount() == 100000);
        CHECK(SalGitGraphCheck(g) == -1);
        // a continued load (cap, then the rest) gives the same rows as one load
        CSalGitGraph g2;
        for (size_t i = 0; i < 50000; i++)
            g2.Add(oids[i], parents[i]);
        for (size_t i = 50000; i < oids.size(); i++)
            g2.Add(oids[i], parents[i]);
        bool same = g2.RowCount() == g.RowCount();
        for (size_t r = 0; same && r < g.RowCount(); r += 997)
            same = g.Row(r).Lane == g2.Row(r).Lane && g.Row(r).Color == g2.Row(r).Color && g.Row(r).SegCount == g2.Row(r).SegCount;
        CHECK(same);
        CHECK(g.MemoryBytes() < 32u * 1024 * 1024);
    }
}

static void TestGitPatch449()
{
    // a CRLF file, a hunk with three changes, and a final line without newline
    std::string diff =
        "diff --git a/f.txt b/f.txt\n"
        "index 1111111..2222222 100644\n"
        "--- a/f.txt\n"
        "+++ b/f.txt\n"
        "@@ -1,5 +1,6 @@ ctx\n"
        " one\r\n"
        "-two\r\n"
        "+TWO\r\n"
        " three\r\n"
        "+inserted\r\n"
        " four\r\n"
        "-five\n"
        "\\ No newline at end of file\n"
        "+FIVE\n"
        "\\ No newline at end of file\n";
    CSalGitDiff d = SalGitParseUnifiedDiff(diff);
    CHECK(d.Valid && d.Hunks.size() == 1 && d.HeaderLines.size() == 4 && d.OldPath == "f.txt" && d.NewPath == "f.txt");
    CHECK(d.ChangedLines == 5 && !d.Binary && SalGitPartialRefusal(d) == NULL);
    if (d.Hunks.size() == 1)
    {
        const CSalGitHunk& h = d.Hunks[0];
        CHECK(h.OldStart == 1 && h.OldCount == 5 && h.NewStart == 1 && h.NewCount == 6 && h.Header == "ctx");
        CHECK(h.Lines.size() == 8);
        CHECK(h.Lines.size() == 8 && h.Lines[0].Bytes == "one\r" && h.Lines[0].OldNo == 1 && h.Lines[0].NewNo == 1);
        CHECK(h.Lines.size() == 8 && h.Lines[6].Op == '-' && h.Lines[6].NoNewlineAtEnd && h.Lines[7].NoNewlineAtEnd);
        CHECK(h.Lines.size() == 8 && h.Lines[4].Op == '+' && h.Lines[4].NewNo == 4 && h.Lines[4].OldNo == 0);
    }
    // whole hunk, stage: the patch reproduces the hunk exactly
    std::string whole = SalGitBuildPartialPatch(d, SalGitSelectHunk(d, 0), sgpmStage);
    CHECK(whole.find("@@ -1,5 +1,6 @@\n one\r\n-two\r\n+TWO\r\n three\r\n+inserted\r\n four\r\n-five\n\\ No newline at end of file\n+FIVE\n\\ No newline at end of file\n") != std::string::npos);
    CHECK(whole.compare(0, 26, "diff --git a/f.txt b/f.txt") == 0);
    // only "+inserted" staged: "-two" becomes context, "+TWO" dropped, "-five" context, "+FIVE" dropped
    CSalGitLineSel sel = SalGitSelectNone(d);
    sel[0][4] = true;
    CHECK(SalGitSelectedChanges(d, sel) == 1);
    std::string one = SalGitBuildPartialPatch(d, sel, sgpmStage);
    CHECK(one.find("@@ -1,5 +1,6 @@\n one\r\n two\r\n three\r\n+inserted\r\n four\r\n five\n\\ No newline at end of file\n") != std::string::npos);
    // the same line unstaged (reverse): "+TWO" and "+FIVE" become context, "-two"/"-five" dropped
    std::string un = SalGitBuildPartialPatch(d, sel, sgpmUnstage);
    CHECK(un.find("@@ -1,5 +1,6 @@\n one\r\n TWO\r\n three\r\n+inserted\r\n four\r\n FIVE\n\\ No newline at end of file\n") != std::string::npos);
    CHECK(SalGitBuildPartialPatch(d, SalGitSelectNone(d), sgpmStage).empty());
    // context lines selected do not count as changes
    CSalGitLineSel ctx = SalGitSelectNone(d);
    ctx[0][0] = true;
    CHECK(SalGitBuildPartialPatch(d, ctx, sgpmStage).empty());

    // two hunks: the second hunk's new start moves by the first hunk's emitted delta
    std::string two =
        "diff --git a/g b/g\n--- a/g\n+++ b/g\n"
        "@@ -1,2 +1,3 @@\n a\n+b\n c\n"
        "@@ -10,2 +11,2 @@\n x\n-y\n+Y\n";
    CSalGitDiff d2 = SalGitParseUnifiedDiff(two);
    CHECK(d2.Hunks.size() == 2);
    CSalGitLineSel s2 = SalGitSelectNone(d2);
    s2[1][1] = s2[1][2] = true;
    std::string p2 = SalGitBuildPartialPatch(d2, s2, sgpmStage);
    CHECK(p2.find("@@ -10,2 +10,2 @@\n x\n-y\n+Y\n") != std::string::npos); // first hunk not staged: no shift
    s2[0][1] = true;
    p2 = SalGitBuildPartialPatch(d2, s2, sgpmStage);
    CHECK(p2.find("@@ -1,2 +1,3 @@\n a\n+b\n c\n@@ -10,2 +11,2 @@") != std::string::npos);

    // binary, LFS pointer, rename, new file, mode-only
    CSalGitDiff bin = SalGitParseUnifiedDiff("diff --git a/i.png b/i.png\nindex 1..2 100644\nBinary files a/i.png and b/i.png differ\n");
    CHECK(bin.Valid && bin.Binary && strcmp(SalGitPartialRefusal(bin), "binary") == 0);
    CSalGitDiff lfs = SalGitParseUnifiedDiff(
        "diff --git a/m.bin b/m.bin\n--- a/m.bin\n+++ b/m.bin\n@@ -1,3 +1,3 @@\n version https://git-lfs.github.com/spec/v1\n"
        "-oid sha256:aaaa\n-size 10\n+oid sha256:bbbb\n+size 20\n");
    CHECK(lfs.Valid && lfs.LfsPointer && strcmp(SalGitPartialRefusal(lfs), "lfs") == 0); // both sides are pointers
    CSalGitDiff lfs2 = SalGitParseUnifiedDiff(
        "diff --git a/m.bin b/m.bin\nnew file mode 100644\n--- /dev/null\n+++ b/m.bin\n@@ -0,0 +1,3 @@\n+version https://git-lfs.github.com/spec/v1\n"
        "+oid sha256:bbbb\n+size 20\n");
    CHECK(lfs2.Valid && lfs2.LfsPointer && lfs2.Kind == sgdkAdded && lfs2.OldPath.empty() && lfs2.NewPath == "m.bin");
    CSalGitDiff ren = SalGitParseUnifiedDiff("diff --git a/o b/n\nsimilarity index 90%\nrename from o\nrename to n\n");
    CHECK(ren.Kind == sgdkRenamed && ren.Similarity == 90 && ren.OldPath == "o" && ren.NewPath == "n" && ren.Hunks.empty());
    CSalGitDiff mode = SalGitParseUnifiedDiff("diff --git a/s b/s\nold mode 100644\nnew mode 100755\n");
    CHECK(mode.Kind == sgdkModeOnly && mode.OldMode == "100644" && mode.NewMode == "100755");
    CHECK(SalGitDiffTooLarge(3 * 1024 * 1024, 10) && SalGitDiffTooLarge(10, 6000) && !SalGitDiffTooLarge(10, 10));

    // side by side: "-two"/"+TWO" paired, "+inserted" alone, "-five"/"+FIVE" paired
    std::vector<CSalGitSideRow> sbs = SalGitSideBySide(d);
    CHECK(sbs.size() == 1 + 6);
    if (sbs.size() == 7)
    {
        CHECK(sbs[0].HunkHeader && sbs[2].Left == 1 && sbs[2].Right == 2);
        CHECK(sbs[4].Left == -1 && sbs[4].Right == 4);
        CHECK(sbs[6].Left == 6 && sbs[6].Right == 7);
    }
    // intra-line
    std::vector<CSalGitRange> ra, rb;
    SalGitIntraLine("int count = 10;", "int total = 10;", &ra, &rb);
    CHECK(ra.size() == 1 && rb.size() == 1 && ra[0].Start == 4 && ra[0].Len == 5 && rb[0].Len == 5);
    SalGitIntraLine("same", "same", &ra, &rb);
    CHECK(ra.empty() && rb.empty());
    SalGitIntraLine("a(b, c)", "a(b, d, c)", &ra, &rb);
    CHECK(ra.empty() && rb.size() == 1);
    SalGitIntraLine("\xC4\x8D"
                    "a",
                    "\xC4\x8C"
                    "a",
                    &ra, &rb); // differs in the 2nd byte of one character
    CHECK(ra.size() == 1 && ra[0].Start == 0 && ra[0].Len == 2);

    CHECK(SalGitDetectEncoding("plain") == sgteUtf8);
    CHECK(SalGitDetectEncoding("\xEF\xBB\xBFx") == sgteUtf8Bom);
    CHECK(SalGitDetectEncoding(std::string("\xFF\xFEx\0", 4)) == sgteUtf16LE);
    CHECK(SalGitDetectEncoding("\xE8\xE9") == sgteCodePage); // CP1250 bytes, not UTF-8
    CHECK(SalGitDetectEncoding("\xC4\x8D") == sgteUtf8);
    CHECK(!SalGitIsValidUtf8("\xC0\x80", 2) && !SalGitIsValidUtf8("\xE2\x82", 2));
}

static void TestGitRules449()
{
    std::wstring out;
    CHECK(SalGitStartFolder(sgpkDisk, L"C:\\work\\repo\\src\\", &out) == sgsrFolder && out == L"C:\\work\\repo\\src");
    CHECK(SalGitStartFolder(sgpkDisk, L"C:\\", &out) == sgsrFolder && out == L"C:\\");
    CHECK(SalGitStartFolder(sgpkArchive, L"C:\\work\\a.zip", &out) == sgsrFolder && out == L"C:\\work");
    CHECK(SalGitStartFolder(sgpkArchive, L"D:\\a.zip", &out) == sgsrFolder && out == L"D:\\");
    CHECK(SalGitStartFolder(sgpkPluginFS, L"ftp://x", &out) == sgsrRefusedFS && out.empty());
    CHECK(SalGitStartFolder(sgpkDisk, L"relative\\x", &out) == sgsrRefusedPath);
    CHECK(SalGitStartFolder(sgpkDisk, L"\\\\srv\\share\\r", &out) == sgsrFolder && out == L"\\\\srv\\share\\r");

    std::vector<std::pair<std::string, std::string>> cfg = {
        {"core.bare", "false"}, {"core.fsmonitor", "true"}, {"core.fsmonitor", "false"}, {"filter.lfs.clean", "git-lfs clean -- %f"}, {"filter.lfs.smudge", "evil.exe %f"}, {"diff.foo.textconv", "x"}, {"alias.st", "status"}, {"alias.x", "!rm -rf"}, {"core.sshCommand", "ssh -i k"}, {"includeIf.gitdir:x.path", "../c"}, {"user.name", "P"}};
    std::vector<CSalGitTrustFinding> f = SalGitTrustFindings(cfg, {"pre-commit", "pre-commit.sample", "readme.txt", "post-checkout.ps1"});
    // fsmonitor=true, lfs smudge (not git-lfs), textconv, alias !, sshCommand, includeIf, 2 hooks
    CHECK(f.size() == 8);
    CHECK(SalGitTrustHash(f) != 0 && SalGitTrustHash(f) == SalGitTrustHash(f) && SalGitTrustHash({}) == 0);
    std::vector<CSalGitTrustFinding> f2 = f;
    f2.pop_back();
    CHECK(SalGitTrustHash(f2) != SalGitTrustHash(f));

    CHECK(SalGitBranchProtected(SALGIT_DEFAULT_PROTECTED, "main") && SalGitBranchProtected(SALGIT_DEFAULT_PROTECTED, "release/1.0"));
    CHECK(!SalGitBranchProtected(SALGIT_DEFAULT_PROTECTED, "feature/main") && !SalGitBranchProtected("", "main"));
    CHECK(SalGitBranchProtected(" hotfix-* ; x", "hotfix-12") && SalGitGlobMatch("a*b?d", "aXYbcd"));

    // review:449 - temporary names, the LFS exemption, neutralizing an untrusted repository
    CHECK(SalGitTempLeafName("dir/sub/a.txt") == "a.txt");
    CHECK(SalGitTempLeafName("x/..\\..\\..\\Startup\\a.bat") == "a.bat");
    CHECK(SalGitTempLeafName("..") == "file" && SalGitTempLeafName("a/. . ") == "file" && SalGitTempLeafName("") == "file");
    CHECK(SalGitTempLeafName("c:evil:stream") == "c_evil_stream");
    CHECK(SalGitTempLeafName("dir/CON.txt") == "_CON.txt" && SalGitTempLeafName("nul") == "_nul" && SalGitTempLeafName("com7.log") == "_com7.log");
    CHECK(SalGitTempLeafName("lpt\xC2\xB9.x") == "_lpt\xC2\xB9.x" && SalGitTempLeafName("console.txt") == "console.txt");
    CHECK(SalGitTempLeafName("a\x01"
                             "b?.txt.") == "a_b_.txt");
    CHECK(!SalGitIsProgramKey("filter.lfs.process", "git-lfs filter-process"));
    CHECK(!SalGitIsProgramKey("filter.lfs.smudge", "git-lfs smudge --skip -- %f"));
    CHECK(SalGitIsProgramKey("filter.lfs.process", "git-lfs filter-process & calc.exe"));
    CHECK(SalGitIsProgramKey("filter.lfs.clean", "git-lfs clean -- %f; x"));
    {
        std::vector<CSalGitTrustFinding> nf = {{"filter.x.clean", "evil"}, {"filter.x.smudge", "evil"}, {"diff.d.textconv", "t"}, {"core.fsmonitor", "m"}, {"hook:pre-commit", ""}, {"include.path", "../x"}};
        std::vector<std::string> na = SalGitNeutralizeArgs(nf);
        CHECK(na.size() == 5 && na[0] == "filter.x.clean=" && na[1] == "filter.x.required=false" && na[2] == "filter.x.smudge=");
        CHECK(na[3] == "diff.d.textconv=" && na[4] == "core.fsmonitor=");
    }

    // pull mode from the effective configuration (Q049)
    CHECK(SalGitPullModeFromConfig("", "") == sgpmUnset);
    CHECK(SalGitPullModeFromConfig("true", "") == sgpmRebase && SalGitPullModeFromConfig("Merges", "") == sgpmRebase);
    CHECK(SalGitPullModeFromConfig("interactive", "only") == sgpmFastForwardOnly); // 451: Git only fast-forwards
    CHECK(SalGitPullModeFromConfig("true", "only") == sgpmFastForwardOnly && SalGitPullModeFromConfig("true", "false") == sgpmRebase);
    CHECK(SalGitPullModeFromConfig("false", "") == sgpmMerge && SalGitPullModeFromConfig("", "false") == sgpmMerge);
    CHECK(SalGitPullModeFromConfig("", "true") == sgpmMerge);
    CHECK(SalGitPullModeFromConfig("", "only") == sgpmFastForwardOnly && SalGitPullModeFromConfig("false", "ONLY") == sgpmFastForwardOnly);
    CHECK(SalGitPullDiverged("hint: ...\nfatal: Not possible to fast-forward, aborting.\n"));
    CHECK(!SalGitPullDiverged("fatal: couldn't find remote ref nope\n"));
    CHECK(SalGitPushRejectedBehind(" ! [rejected]        main -> main (fetch first)\nerror: failed to push some refs\n"));
    CHECK(SalGitPushRejectedBehind(" ! [rejected]        main -> main (non-fast-forward)\nhint: Updates were rejected because the tip of your current branch is behind\n"));
    CHECK(!SalGitPushRejectedBehind(" ! [remote rejected] main -> main (pre-receive hook declined)\n"));
    CHECK(!SalGitPushRejectedBehind("fatal: Authentication failed for 'https://example.invalid/r.git/'\n"));
    CHECK(!SalGitPushRejectedBehind(" ! [rejected]        main -> main (stale info)\n"));
    CHECK(SalGitLeaseArg("main", "0123abcd") == "--force-with-lease=refs/heads/main:0123abcd");
    CHECK(SalGitLeaseArg("feature/x", "") == "--force-with-lease=refs/heads/feature/x:");

    CHECK(SalGitWarnLargeFile(20u << 20, 10u << 20, false, "data/big.bin", ""));
    CHECK(!SalGitWarnLargeFile(20u << 20, 10u << 20, true, "data/big.bin", ""));
    CHECK(!SalGitWarnLargeFile(5u << 20, 10u << 20, false, "data/big.bin", ""));
    CHECK(!SalGitWarnLargeFile(20u << 20, 10u << 20, false, "data/big.BIN", "*.bin;.psd"));
    CHECK(!SalGitWarnLargeFile(20u << 20, 10u << 20, false, "x.psd", "*.bin;.psd"));

    std::vector<CSalGitSnapshotRef> snaps;
    long long now = 1800000000;
    for (int i = 0; i < 60; i++)
        snaps.push_back({"refs/tandem/safety/" + std::to_string(i), now - (long long)i * 86400});
    std::vector<std::string> prune = SalGitSnapshotsToPrune(snaps, now);
    // 60 refs, one a day: the newest 50 are kept; of the other 10 (days 50..59) all are older than 30 days
    CHECK(prune.size() == 10);
    CHECK(SalGitSnapshotsToPrune(snaps, now, 55, 10).size() == 4); // days 56..59
    CHECK(SalGitSnapshotRefName(2026, 12, 3, 9, 5, 7, 2) == "refs/tandem/safety/20261203T090507Z-2");

    std::vector<std::string> dirs = SalGitMktreeDirs({"a/b/c.txt", "a/d.txt", "e.txt", "a/b/f/g"});
    CHECK(dirs.size() == 4 && dirs[0] == "a/b/f" && dirs[1] == "a/b" && dirs[2] == "a" && dirs[3] == "");
    std::vector<CSalGitTreeEntry> files = {{"a/b/c.txt", "100644", std::string(40, '1')}, {"e.txt", "100755", std::string(40, '2')}};
    std::vector<CSalGitTreeEntry> trees = {{"a", "040000", std::string(40, '3')}, {"a/b", "040000", std::string(40, '4')}};
    std::string root = SalGitMktreeInput("", files, trees);
    CHECK(root == "040000 tree " + std::string(40, '3') + "\ta" + std::string(1, '\0') + "100755 blob " + std::string(40, '2') + "\te.txt" + std::string(1, '\0'));
    CHECK(SalGitMktreeInput("a/b", files, trees) == "100644 blob " + std::string(40, '1') + "\tc.txt" + std::string(1, '\0'));

    CHECK(SalGitSafetyOf(sgoDiscardTracked) == sgsRecord && SalGitSafetyOf(sgoDiscardUntracked, false) == sgsUnrecoverable);
    CHECK(SalGitSafetyOf(sgoForcePush) == sgsRemote && SalGitSafetyOf(sgoCommit) == sgsReflog && SalGitSafetyOf(sgoStatus) == sgsReadOnly);

    CSalGitCollapse c = SalGitCollapseFor(1280);
    CHECK(c.ToolbarLabels && c.RightGroupInline && c.ShowAuthor && c.Sidebar && !c.LowerStacked);
    c = SalGitCollapseFor(990);
    CHECK(!c.ToolbarLabels && c.RightGroupInline);
    c = SalGitCollapseFor(850);
    CHECK(!c.RightGroupInline && !c.ShowAuthor && !c.Sidebar && c.ShowDate && c.ShowCommit);
    c = SalGitCollapseFor(720);
    CHECK(!c.ShowDate && !c.ShowCommit && c.LowerStacked);

    CSalGitJournalEntry e;
    e.Time = "2026-12-03T10:00:00Z";
    e.Op = "discard";
    e.Safety = 2;
    e.Result = "ok";
    e.RefMoves = {"refs/heads/main:" + std::string(40, 'a') + ":" + std::string(40, 'b')};
    e.IndexBefore = std::string(40, 'c');
    e.IndexAfter = std::string(40, 'd');
    e.Snapshot = "refs/tandem/safety/x";
    e.Files = 3;
    e.Summary = "tab\there\nnewline \\ backslash";
    std::string line = SalGitJournalFormat(e);
    CHECK(line.find('\n') == std::string::npos);
    CSalGitJournalEntry back;
    CHECK(SalGitJournalParse(line + "\r\n", &back) && back.Summary == e.Summary && back.RefMoves.size() == 1 &&
          back.IndexAfter == e.IndexAfter && back.Files == 3 && back.Safety == 2 && back.Snapshot == e.Snapshot);
    CHECK(back.FilesAfter.empty());
    e.FilesAfter = std::string(40, 'e'); // the files as the operation left them (Undo's check)
    CHECK(SalGitJournalParse(SalGitJournalFormat(e), &back) && back.Snapshot == e.Snapshot && back.FilesAfter == e.FilesAfter &&
          back.Summary == e.Summary);
    CHECK(SalGitJournalParse("t\tdiscard\t2\tok\tref=\tindex=a:b\tsnapshot=refs/tandem/safety/old\tfiles=1\ts", &back) &&
          back.Snapshot == "refs/tandem/safety/old" && back.FilesAfter.empty()); // an older line
    CHECK(!SalGitJournalParse("broken\tline", &back));
    // the journal keeps its last 500 lines (review 449 R5)
    {
        bool tr = true;
        CHECK(SalGitJournalKeepLast("a\nb\nc\n", 2, &tr) == "b\nc\n" && tr);
        CHECK(SalGitJournalKeepLast("a\nb\nc\n", 3, &tr) == "a\nb\nc\n" && !tr);
        CHECK(SalGitJournalKeepLast("a\nb\nc", 2, &tr) == "b\nc" && tr);
        CHECK(SalGitJournalKeepLast("a\nb\nc", 1, &tr) == "c" && tr);
        CHECK(SalGitJournalKeepLast("", 500, &tr).empty() && !tr);
        CHECK(SalGitJournalKeepLast("a\n\nc\n", 2, &tr) == "\nc\n" && tr); // an empty line is a line
        CHECK(SalGitJournalKeepLast("x\n", 0, &tr).empty() && tr);
        std::string big;
        for (int i = 0; i < 600; i++)
            big += "line " + std::to_string(i) + "\n";
        std::string kept = SalGitJournalKeepLast(big, 500, &tr);
        CHECK(tr && kept.compare(0, 9, "line 100\n") == 0 && std::count(kept.begin(), kept.end(), '\n') == 500);
        CHECK(SalGitJournalKeepLast(kept, 500, &tr) == kept && !tr);
    }
    // conflict words (V2-06)
    CHECK(SalGitConflictWords("UU", false) == 0 && SalGitConflictWords("AA", true) == 1 && SalGitConflictWords("DD", true) == 6);
    CHECK(SalGitConflictWords("DU", false) == 2 && SalGitConflictWords("DU", true) == 3);
    CHECK(SalGitConflictWords("UD", false) == 3 && SalGitConflictWords("UD", true) == 2);
    CHECK(SalGitConflictWords("AU", false) == 4 && SalGitConflictWords("UA", false) == 5 && SalGitConflictWords("AU", true) == 5);
    CHECK(SalGitConflictWords("M ", false) == -1 && SalGitConflictWords("", true) == -1);
    // the failure headline (V2-02)
    {
        CSalGitFailure f = SalGitFailureHeadline("To C:\\r\\remote.git\n ! [rejected]        main -> main (stale info)\nerror: failed to push some refs to 'x'\n");
        CHECK(f.Kind == sgfPushStale);
        f = SalGitFailureHeadline("To u\n ! [rejected]        main -> main (fetch first)\nerror: failed\nhint: Updates were rejected");
        CHECK(f.Kind == sgfPushBehind);
        f = SalGitFailureHeadline("To u\r\n ! [rejected]        main -> main (non-fast-forward)\r\n");
        CHECK(f.Kind == sgfPushBehind);
        f = SalGitFailureHeadline("To u\n ! [remote rejected] main -> main (pre-receive hook declined)\nerror: failed");
        CHECK(f.Kind == sgfRemoteRefused && f.Text == "pre-receive hook declined");
        f = SalGitFailureHeadline("Cloning into 'x'...\nfatal: repository 'y' not found\n");
        CHECK(f.Kind == sgfLine && f.Text == "repository 'y' not found");
        f = SalGitFailureHeadline("From u\nerror: Your local changes would be overwritten");
        CHECK(f.Kind == sgfLine && f.Text == "Your local changes would be overwritten");
        f = SalGitFailureHeadline("To u\nsomething else");
        CHECK(f.Kind == sgfLine && f.Text == "something else");
        f = SalGitFailureHeadline("");
        CHECK(f.Kind == sgfLine && f.Text.empty());
        f = SalGitFailureHeadline(" ! [rejected]        v1 -> v1 (already exists)");
        CHECK(f.Kind == sgfLine && f.Text == "! [rejected]        v1 -> v1 (already exists)");
    }
    std::string rn, ro, rnew;
    CHECK(SalGitSplitRefMove(e.RefMoves[0], &rn, &ro, &rnew) && rn == "refs/heads/main" && ro == std::string(40, 'a'));
    CHECK(!SalGitSplitRefMove("x", &rn, &ro, &rnew));

    std::vector<CSalGitRecent> rec;
    for (int i = 0; i < 25; i++)
        SalGitRecentTouch(&rec, {L"C:\\r" + std::to_wstring(i), "id" + std::to_string(i), (unsigned long long)i});
    CHECK(rec.size() == 20 && rec[0].Path == L"C:\\r24");
    SalGitRecentTouch(&rec, {L"D:\\other\\spelling", "id10", 99});
    CHECK(rec.size() == 20 && rec[0].Identity == "id10" && rec[0].Path == L"D:\\other\\spelling");
    SalGitRecentTouch(&rec, {L"c:\\R23", "", 100});
    CHECK(rec.size() == 20 && rec[0].Path == L"c:\\R23"); // same path, case ignored, no identity

    CHECK(SalGitInitials("Pavel Stupka") == "PS");
    CHECK(SalGitInitials("pavel") == "P");
    CHECK(SalGitInitials("\xC5\xA0"
                         "imon Novak") == "\xC5\xA0"
                                          "N");
    CHECK(SalGitInitials("") == "?" && SalGitInitials("  ") == "?");
    CHECK(SalGitAvatarColorIndex("A@x", 8) == SalGitAvatarColorIndex("a@X", 8));

    CHECK(SalGitContrast(0x000000, 0xFFFFFF) > 20.9 && SalGitContrast(0xFFFFFF, 0xFFFFFF) < 1.01);
    CHECK(SalGitContrast(0xD47800, 0xFFFFFF) >= 4.5); // the Fluent accent 0078D4 on white
    CHECK(SalGitContrast(0xD77800, 0xFFFFFF) > 4.49); // 0078D7 (COLOR_HIGHLIGHT) on white: 4.50

    CHECK(SalGitIgnorePattern("src/a.log", sgikThisFile) == "/src/a.log");
    CHECK(SalGitIgnorePattern("src/a.log", sgikExtension) == "*.log");
    CHECK(SalGitIgnorePattern("src/a.log", sgikFolder) == "/src/");
    CHECK(SalGitIgnorePattern("a.log", sgikFolder).empty());
    CHECK(SalGitIgnorePattern(".gitattributes", sgikExtension).empty());
    CHECK(SalGitIgnorePattern("x[1]*.txt", sgikThisFile) == "/x\\[1]\\*.txt");
}

static void TestPluginApi111()
{
    CHECK(SalPlugReq111IsAbsolute(L"C:\\a.txt") && SalPlugReq111IsAbsolute(L"\\\\srv\\share\\x") && SalPlugReq111IsAbsolute(L"\\\\?\\C:\\x"));
    CHECK(!SalPlugReq111IsAbsolute(L"") && !SalPlugReq111IsAbsolute(nullptr) && !SalPlugReq111IsAbsolute(L"C:a.txt"));
    CHECK(!SalPlugReq111IsAbsolute(L"a\\b") && !SalPlugReq111IsAbsolute(L"\\a") && !SalPlugReq111IsAbsolute(L"\\\\\\x"));
    CHECK(SalPlugReq111Valid(sprkView, L"C:\\f", nullptr) && !SalPlugReq111Valid(sprkView, L"C:\\f", L"C:\\g"));
    CHECK(SalPlugReq111Valid(sprkCompare, L"C:\\f", L"D:\\g") && !SalPlugReq111Valid(sprkCompare, L"C:\\f", L""));
    std::deque<CSalPlugReq111> q;
    CHECK(SalPlugReq111Push(q, sprkEdit, L"C:\\one", nullptr));
    CHECK(SalPlugReq111Push(q, sprkCompare, L"C:\\a", L"C:\\b"));
    CHECK(!SalPlugReq111Push(q, sprkShell, L"rel", nullptr) && q.size() == 2);
    // the long path and the name outside the code page are copied whole
    std::wstring longName = L"C:\\" + std::wstring(5000, L'x') + L"\\\x010D.txt";
    CHECK(SalPlugReq111Push(q, sprkView, longName.c_str(), nullptr));
    CSalPlugReq111 r;
    CHECK(SalPlugReq111Pop(q, &r) && r.Kind == sprkEdit && r.First == L"C:\\one");
    CHECK(SalPlugReq111Pop(q, &r) && r.Kind == sprkCompare && r.Second == L"C:\\b");
    CHECK(SalPlugReq111Pop(q, &r) && r.First == longName && !SalPlugReq111Pop(q, &r));
    for (int i = 0; i < SALPLUGREQ111_MAX_QUEUED; i++)
        SalPlugReq111Push(q, sprkView, L"C:\\f", nullptr);
    CHECK(q.size() == SALPLUGREQ111_MAX_QUEUED && !SalPlugReq111Push(q, sprkView, L"C:\\f", nullptr));
}

static void TestGitClient449()
{
    TestPluginApi111();
    TestGitQuoteAndVersion449();
    TestGitRevParse449();
    TestGitConfigAndRefs449();
    TestGitStatus449();
    TestGitLog449();
    TestGitProgressAndUrls449();
    TestGitGraph449();
    TestGitPatch449();
    TestGitRules449();
}
