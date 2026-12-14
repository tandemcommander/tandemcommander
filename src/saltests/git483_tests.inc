// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// git483_tests.inc - feature 483 (the Git Client's trust scan sees a hook named in any letter
// case): saltests of SalGitIsHookFile and the rider keys of SalGitIsProgramKey in
// src/common/salgitrules.h (contract specs/483-git-hook-name-case/contracts/hook-name-rule.md).
// Included by saltests.cpp after git455_tests.inc (which includes salgitrules.h).

static void TestGitHookCase483()
{
    // Git for Windows runs a hook whatever the letter case of its file name (NTFS): a finding
    CHECK(SalGitIsHookFile("post-checkout"));
    CHECK(SalGitIsHookFile("Post-Checkout"));
    CHECK(SalGitIsHookFile("POST-CHECKOUT"));
    CHECK(SalGitIsHookFile("pRe-CoMmIt"));
    CHECK(SalGitIsHookFile("Update"));
    CHECK(SalGitIsHookFile("Reference-Transaction"));
    // ... also with Git for Windows' .exe suffix, in any case
    CHECK(SalGitIsHookFile("pre-commit.exe"));
    CHECK(SalGitIsHookFile("PRE-COMMIT.EXE"));
    CHECK(SalGitIsHookFile("Pre-Commit.Exe"));
    // a sample file is never run, whatever the case of its suffix
    CHECK(!SalGitIsHookFile("pre-commit.sample"));
    CHECK(!SalGitIsHookFile("pre-commit.SAMPLE"));
    CHECK(!SalGitIsHookFile("POST-CHECKOUT.Sample"));
    CHECK(!SalGitIsHookFile("x.SAMPLE"));
    // names Git never runs stay no finding
    CHECK(!SalGitIsHookFile("README"));
    CHECK(!SalGitIsHookFile("notes.txt"));
    CHECK(!SalGitIsHookFile("post-checkouts"));
    CHECK(!SalGitIsHookFile(""));
    // letters outside ASCII are not folded (NTFS does not fold them to ASCII; Git did not run them):
    // U+017F (long s) and U+0131 (dotless i) in UTF-8
    CHECK(!SalGitIsHookFile("po\xC5\xBFt-checkout"));
    CHECK(!SalGitIsHookFile("comm\xC4\xB1t-msg"));

    // the finding keeps the name as it is on disk (FR-004) - the trust question shows it
    std::vector<CSalGitTrustFinding> f = SalGitTrustFindingsAt({}, {{"Post-Checkout", "40:01"}}, "");
    CHECK(f.size() == 1 && f[0].Key == "hook:Post-Checkout" && f[0].Value == "40:01");
    CHECK(SalGitTrustFindingsAt({}, {{"pre-commit.SAMPLE", "1:1"}, {"README", "1:1"}}, "").empty());
    std::vector<CSalGitTrustFinding> g = SalGitTrustFindings({}, {"PRE-COMMIT.EXE"});
    CHECK(g.size() == 1 && g[0].Key == "hook:PRE-COMMIT.EXE");
    // a mixed-case hook changes the trust value of a repository that had no hook
    CHECK(SalGitTrustHash(f) != SalGitTrustHash({}));

    // rider: the keys that choose the graphical merge / diff tool are findings like merge.tool
    CHECK(SalGitIsProgramKey("merge.guitool", "x"));
    CHECK(SalGitIsProgramKey("diff.guitool", "x"));
    CHECK(SalGitIsProgramKey("mergetool.guiDefault", "true"));
    CHECK(SalGitIsProgramKey("Merge.GuiTool", "x"));
    CHECK(SalGitIsProgramKey("merge.tool", "x") && SalGitIsProgramKey("diff.tool", "x"));
    CHECK(!SalGitIsProgramKey("mergetool.keepBackup", "false"));
    CHECK(!SalGitIsProgramKey("diff.renames", "true"));
}
