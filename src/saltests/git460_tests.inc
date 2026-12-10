// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// git460_tests.inc - feature 460 (the Git Client's sidebar remembers its folds per repository):
// saltests of the pure rules in src/common/salgitsidebar.h. Included by saltests.cpp after
// git458_tests.inc.

#include "salgitsidebar.h"

// FR-004: the defaults - WORKSPACE and BRANCHES expanded, TAGS, REMOTES, STASHES collapsed
static void TestGitSidebarDefaults460()
{
    std::set<std::string> d = SalGitSidebarDefaultCollapsed();
    CHECK(d.size() == 3);
    CHECK(d.count("S:tags") == 1 && d.count("S:remotes") == 1 && d.count("S:stashes") == 1);
    CHECK(d.count("S:branches") == 0 && d.count("S:workspace") == 0);
}

// FR-001, FR-003, FR-009: the stored form round-trips; what cannot be read means "the defaults"
static void TestGitSidebarStore460()
{
    std::set<std::string> s = {"S:branches", "F:feature", "F:feature/ui", "R:upstream"};
    std::string enc = SalGitSidebarEncode(s);
    CHECK(enc == "1\nS:branches\nF:feature\nF:feature/ui\nR:upstream\n"); // sections first
    std::set<std::string> back = {"S:x"};
    CHECK(SalGitSidebarDecode(enc, &back) && back == s);
    // everything expanded is a stored state of its own, not "no state"
    CHECK(SalGitSidebarEncode({}) == "1\n");
    back = {"S:tags"};
    CHECK(SalGitSidebarDecode("1\n", &back) && back.empty());
    // no state / another version / damaged: false, the set untouched
    back = {"S:tags"};
    CHECK(!SalGitSidebarDecode("", &back) && back.size() == 1);
    CHECK(!SalGitSidebarDecode("2\nS:tags\n", &back) && back.size() == 1);
    CHECK(!SalGitSidebarDecode("S:tags\n", &back) && back.size() == 1);
    CHECK(!SalGitSidebarDecode("1", &back) && back.size() == 1);
    // unreadable keys are skipped, readable ones kept; a last line without '\n' counts
    CHECK(SalGitSidebarDecode("1\nX:a\nS:\nF:a\r\nS:tags\n\nR:o", &back));
    CHECK(back == std::set<std::string>({"S:tags", "R:o"}));
    CHECK(SalGitSidebarDecode(std::string("1\nF:a\0b\nS:tags\n", 15), &back) && back == std::set<std::string>({"S:tags"}));
    // a key that cannot be stored is left out of the stored form (the rest stays)
    CHECK(SalGitSidebarEncode({"F:a\nS:x", "S:tags", "Z:q", ""}) == "1\nS:tags\n");
    // UTF-8 names stay byte for byte
    std::set<std::string> u = {"F:\xC5\xA1koda", "R:p\xC5\x99\xC3\xAD"};
    CHECK(SalGitSidebarDecode(SalGitSidebarEncode(u), &back) && back == u);
}

// FR-006: the state stays bounded
static void TestGitSidebarBounds460()
{
    std::set<std::string> many;
    for (int i = 0; i < 400; i++)
        many.insert("F:f" + std::to_string(1000 + i));
    many.insert("S:tags");
    std::string enc = SalGitSidebarEncode(many);
    std::set<std::string> back;
    CHECK(SalGitSidebarDecode(enc, &back) && (int)back.size() == SALGIT_SIDEBAR_MAX_KEYS);
    CHECK(back.count("S:tags") == 1); // a section is never the one dropped
    // a decoded state is bounded too
    std::string big = "1\n";
    for (int i = 0; i < 400; i++)
        big += "F:g" + std::to_string(1000 + i) + "\n";
    CHECK(SalGitSidebarDecode(big, &back) && (int)back.size() == SALGIT_SIDEBAR_MAX_KEYS);
    std::string longKey = "F:" + std::string(SALGIT_SIDEBAR_MAX_KEY, 'a');
    CHECK(!SalGitSidebarKeyOk(longKey) && SalGitSidebarKeyOk(longKey.substr(0, SALGIT_SIDEBAR_MAX_KEY)));
}

// FR-006: folders and remotes that are gone are forgotten; sections and nested folders stay
static void TestGitSidebarPrune460()
{
    std::set<std::string> s = {"S:tags", "S:workspace", "F:feature", "F:feature/ui", "F:old", "F:fea", "R:origin", "R:gone", "R:orig"};
    std::vector<std::string> locals = {"main", "feature/ui/button", "feature/x", "old"};
    std::vector<std::string> remotes = {"origin/main", "origin/HEAD", "originx/main"};
    std::set<std::string> p = SalGitSidebarPrune(s, locals, remotes);
    // "F:old": "old" is a branch, not a folder; "F:fea" is not a folder of "feature/x"; "R:orig" not of "origin/main"
    CHECK(p == std::set<std::string>({"S:tags", "S:workspace", "F:feature", "F:feature/ui", "R:origin"}));
    // nothing loaded: every folder and remote goes, sections stay
    CHECK(SalGitSidebarPrune(s, {}, {}) == std::set<std::string>({"S:tags", "S:workspace"}));
    // a folder name that ends with '/' never matches by accident
    CHECK(SalGitSidebarPrune({"F:a"}, {"a/"}, {}).empty());
}

// FR-007: a fold the user cannot see is not changed
static void TestGitSidebarToggle460()
{
    CHECK(SalGitSidebarCanToggle(false, true, 3));
    CHECK(SalGitSidebarCanToggle(false, true, -1)); // WORKSPACE has no count
    CHECK(SalGitSidebarCanToggle(false, false, 0)); // a folder or remote
    CHECK(!SalGitSidebarCanToggle(false, true, 0)); // an empty section always shows collapsed
    CHECK(!SalGitSidebarCanToggle(true, true, 3));  // the filter shows every group expanded
    CHECK(!SalGitSidebarCanToggle(true, false, 0));
}

static void TestGit460()
{
    TestGitSidebarDefaults460();
    TestGitSidebarStore460();
    TestGitSidebarBounds460();
    TestGitSidebarPrune460();
    TestGitSidebarToggle460();
}
