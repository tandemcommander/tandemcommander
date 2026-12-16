// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// git507_tests.inc - feature 507 (the Git Client's Push with tags pushes every tag of the branch the remote
// does not have, lightweight too, and says which): saltests of SalGitPushTagPlan, SalGitIsTagRefLine,
// SalGitPushTagArgCost, SalGitPushNewTags and the sgfTagExists headline of SalGitFailureHeadline
// (src/common/salgitrules.h). Included by saltests.cpp after git504_tests.inc.

#include "salgitrules.h"

// the push's tag arguments before 507: the option added --follow-tags, which names no tag (Git then
// pushed only annotated ones) - the negative control of the plan's rows
static std::vector<std::string> OldPushTagArgs507(const std::vector<std::string>&, const std::vector<std::string>&)
{
    return {"--follow-tags"};
}

// the first rejected line decided the headline before 507 (a tag clash came out as Git's raw line)
static CSalGitFailure OldHeadline507(const std::string& msg)
{
    CSalGitFailure r;
    size_t p = 0;
    while (p <= msg.size())
    {
        size_t e = msg.find_first_of("\r\n", p);
        std::string l = msg.substr(p, e == std::string::npos ? std::string::npos : e - p);
        size_t a = l.find_first_not_of(" \t");
        l = a == std::string::npos ? std::string() : l.substr(a);
        if (l.compare(0, 12, "! [rejected]") == 0)
        {
            size_t o = l.rfind('(');
            std::string why = o != std::string::npos && l.back() == ')' ? l.substr(o + 1, l.size() - o - 2) : std::string();
            if (why == "non-fast-forward" || why == "fetch first")
                r.Kind = sgfPushBehind;
            else if (why == "stale info")
                r.Kind = sgfPushStale;
            else
                r.Text = l;
            return r;
        }
        if (e == std::string::npos)
            break;
        p = e + 1;
    }
    return r;
}

static bool Has507(const std::vector<std::string>& v, const std::string& s)
{
    return std::find(v.begin(), v.end(), s) != v.end();
}

static void TestGit507()
{
    // --- the tag lines ---
    CHECK(SalGitIsTagRefLine("refs/tags/v1.0"));
    CHECK(SalGitIsTagRefLine("refs/tags/release/0.6.1"));
    CHECK(SalGitIsTagRefLine("refs/tags/\xC4\x8D\x65sk\xC3\xBD")); // "cesky" with diacritics (UTF-8)
    CHECK(SalGitIsTagRefLine("refs/tags/a\"b"));                     // a '"' is a valid ref name character
    CHECK(!SalGitIsTagRefLine("refs/tags/"));
    CHECK(!SalGitIsTagRefLine("refs/heads/main"));
    CHECK(!SalGitIsTagRefLine("refs/tags/a b"));
    CHECK(!SalGitIsTagRefLine("refs/tags/a:b"));
    CHECK(!SalGitIsTagRefLine("refs/tags/a^"));
    CHECK(!SalGitIsTagRefLine("refs/tags/*"));
    CHECK(!SalGitIsTagRefLine("refs/tags/a\tb"));
    CHECK(!SalGitIsTagRefLine("refs/tags/a/"));
    CHECK(!SalGitIsTagRefLine(""));
    CHECK(SalGitPushTagArgCost("refs/tags/v1") == 13);
    CHECK(SalGitPushTagArgCost("refs/tags/a\"b") == 13 + 1 + 1 + 2); // escaped quote + the quotes around it

    // --- the plan: explicit names, lightweight and annotated alike (the item's rows) ---
    {
        std::vector<std::string> all = {"refs/tags/an1", "refs/tags/lw1", "refs/tags/side1", "refs/tags/treetag"};
        std::vector<std::string> chosen = {"refs/tags/an1", "refs/tags/lw1"};
        CSalGitPushTagPlan p = SalGitPushTagPlan(all, chosen);
        CHECK(p.Mode == sgptExplicit && p.Count == 2);
        CHECK(p.Args.size() == 2 && p.Args[0] == "refs/tags/an1" && p.Args[1] == "refs/tags/lw1");
        CHECK(!Has507(p.Args, "refs/tags/side1") && !Has507(p.Args, "refs/tags/treetag"));
        CHECK(!Has507(p.Args, "--follow-tags") && !Has507(p.Args, "--tags"));
        for (const std::string& a : p.Args)
            CHECK(!a.empty() && a[0] != '+'); // never forced
        // negative control: before 507 the lightweight tag was not named at all
        std::vector<std::string> old = OldPushTagArgs507(all, chosen);
        CHECK(!Has507(old, "refs/tags/lw1"));
    }
    // nothing in the branch: nothing added; duplicates and odd lines dropped
    {
        CSalGitPushTagPlan p = SalGitPushTagPlan({"refs/tags/x"}, {});
        CHECK(p.Mode == sgptNone && p.Args.empty() && p.Count == 0);
        p = SalGitPushTagPlan({"refs/tags/a"}, {"refs/tags/a", "refs/tags/a", "", "refs/heads/main", "refs/tags/b c"});
        CHECK(p.Mode == sgptExplicit && p.Args.size() == 1 && p.Args[0] == "refs/tags/a" && p.Count == 1);
    }
    // the budget's edge: exactly fits / one over
    {
        std::vector<std::string> chosen = {"refs/tags/v1", "refs/tags/v2"}; // 13 + 13
        CHECK(SalGitPushTagPlan(chosen, chosen, 26).Mode == sgptExplicit);
        CSalGitPushTagPlan p = SalGitPushTagPlan(chosen, chosen, 25);
        // over: the exclusion form - nothing to exclude, only the glob (24 bytes) fits 25
        CHECK(p.Mode == sgptExclude && p.Args.size() == 1 && p.Args[0] == "refs/tags/*:refs/tags/*");
    }
    // the exclusion form: every other local tag excluded, the chosen ones not
    {
        std::vector<std::string> chosen, all;
        for (int i = 0; i < 2000; i++)
        {
            char b[40];
            sprintf_s(b, "refs/tags/release-%04d", i);
            chosen.push_back(b);
            all.push_back(b);
        }
        all.push_back("refs/tags/other1");
        all.push_back("refs/tags/treetag");
        CSalGitPushTagPlan p = SalGitPushTagPlan(all, chosen);
        CHECK(p.Mode == sgptExclude && p.Count == 2000);
        CHECK(p.Args.size() == 3 && p.Args[0] == "refs/tags/*:refs/tags/*" && Has507(p.Args, "^refs/tags/other1") &&
              Has507(p.Args, "^refs/tags/treetag"));
        CHECK(!Has507(p.Args, "^refs/tags/release-0001"));
        // a line of 'all' that cannot be excluded safely: refused, never globbed along
        std::vector<std::string> odd = all;
        odd.push_back("refs/tags/x y");
        CHECK(SalGitPushTagPlan(odd, chosen).Mode == sgptTooMany);
        // neither fits: refused
        std::vector<std::string> many = chosen;
        for (int i = 0; i < 2000; i++)
        {
            char b[40];
            sprintf_s(b, "refs/tags/other-%04d", i);
            many.push_back(b);
        }
        CSalGitPushTagPlan t = SalGitPushTagPlan(many, chosen);
        CHECK(t.Mode == sgptTooMany && t.Args.empty() && t.Count == 2000);
        // the explicit list is the one used whenever it fits, though the other is shorter
        CSalGitPushTagPlan e = SalGitPushTagPlan(all, {"refs/tags/release-0001"});
        CHECK(e.Mode == sgptExplicit && e.Args.size() == 1);
    }

    // --- the new tags of a push's output ---
    {
        std::string out = "Enumerating objects: 1, done.\r\nTo C:/fx/remote.git\n"
                          "   1a2b3c4..5d6e7f8  main -> main\n"
                          " * [new tag]         lw1 -> lw1\r\n"
                          " * [new tag]         an1 -> an1\n"
                          " = [up to date]      old -> old\n"
                          "remote:  * [new tag]         fake -> fake\n"
                          " * [new branch]      feat -> feat\n"
                          " ! [rejected]        clash -> clash (already exists)\n"
                          " * [new tag]         lw1 -> lw1\n";
        std::vector<std::string> t = SalGitPushNewTags(out);
        CHECK(t.size() == 2 && t[0] == "lw1" && t[1] == "an1");
        CHECK(SalGitPushNewTags("Everything up-to-date\n").empty());
        CHECK(SalGitPushNewTags("").empty());
        CHECK(SalGitPushNewTags(" * [new tag]          -> x\n").empty()); // no source: not Git's form
        CHECK(SalGitPushNewTags(" * [new tag]         v1.0 -> v1.0").size() == 1); // the last line without its end
    }

    // --- the headline of a tag clash, and its precedence ---
    {
        std::string clash = "To C:/fx/remote.git\n * [new tag]         lw3 -> lw3\n"
                            " ! [rejected]        clash -> clash (already exists)\n"
                            "error: failed to push some refs to 'C:/fx/remote.git'\n"
                            "hint: Updates were rejected because the tag already exists in the remote.\n";
        CSalGitFailure f = SalGitFailureHeadline(clash);
        CHECK(f.Kind == sgfTagExists && f.Text == "clash");
        CHECK(OldHeadline507(clash).Kind == sgfLine && OldHeadline507(clash).Text.find("clash") != std::string::npos); // before: Git's raw line
        CHECK(!SalGitPushRejectedBehind(clash)); // no Pull / Force Push question for it
        // the branch is behind as well: the branch's headline and question lead (FR-007a), in either order
        std::string both = "To u\n ! [rejected]        clash -> clash (already exists)\n"
                           " ! [rejected]        main -> main (fetch first)\n"
                           "error: failed to push some refs to 'u'\n"
                           "hint: Updates were rejected because the remote contains work that you do not\n"
                           "hint: Updates were rejected because the tag already exists in the remote.\n";
        CHECK(SalGitFailureHeadline(both).Kind == sgfPushBehind);
        CHECK(SalGitPushRejectedBehind(both) && SalGitPushRejectedIncludes(both, "main"));
        std::string both2 = "To u\n ! [rejected]        main -> main (non-fast-forward)\n"
                            " ! [rejected]        clash -> clash (already exists)\n"
                            "hint: Updates were rejected because the tag already exists in the remote.\n";
        CHECK(SalGitFailureHeadline(both2).Kind == sgfPushBehind);
        // "already exists" without Git's tag hint stays Git's own line
        f = SalGitFailureHeadline("To u\n ! [rejected]        x -> x (already exists)\nerror: failed\n");
        CHECK(f.Kind == sgfLine && f.Text == "! [rejected]        x -> x (already exists)");
        // a hook's refusal of the tag stays the remote's reason
        f = SalGitFailureHeadline("To u\n ! [remote rejected] v1 -> v1 (pre-receive hook declined)\nerror: failed\n");
        CHECK(f.Kind == sgfRemoteRefused && f.Text == "pre-receive hook declined");
        // two clashes: the first is named
        f = SalGitFailureHeadline("To u\n ! [rejected]        a1 -> a1 (already exists)\n ! [rejected]        b1 -> b1 (already exists)\n"
                                  "hint: Updates were rejected because the tag already exists in the remote.\n");
        CHECK(f.Kind == sgfTagExists && f.Text == "a1");
    }
}
