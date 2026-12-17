// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// git510_tests.inc - feature 510 (the Git Client shows Git LFS's progress, which git-lfs prints on
// stdout; Checkout LFS Files runs without --literal-pathspecs): saltests of the pure rules in
// src/common/salgitprogress.h and src/common/salgitrules.h. Included by saltests.cpp after
// git508_tests.inc.

#include "salgitprogress.h"
#include "salgitrules.h"

// the meter lines as git-lfs 3.7.1 printed them (measured, fix-log.md), with their padding
static const char* const Git510Pad = "                                ";

// FR-001 / FR-003: Git LFS's meters on stdout become the status, with their numbers
static void TestGitLfsStdout510()
{
    std::string down = std::string("Downloading LFS objects:  33% (1/3), 5.5 MB | 2.5 MB/s") + Git510Pad;
    CSalGitProgressLine p = SalGitProgressForStatusStream(down, false);
    CHECK(p.IsProgress && !p.Server && p.Phase == sgphLfsDownload && p.Percent == 33 && p.Done == 1 && p.Total == 3);
    CHECK(p.Amount == "5.5 MB" && p.Rate == "2.5 MB/s" && !p.Finished);
    p = SalGitProgressForStatusStream(std::string("Downloading LFS objects:   0% (0/1), 0 B | 0 B/s") + Git510Pad, false);
    CHECK(p.IsProgress && p.Phase == sgphLfsDownload && p.Percent == 0 && p.Done == 0 && p.Total == 1 && p.Amount == "0 B");
    p = SalGitProgressForStatusStream("Checking out LFS objects: 100% (3/3), 15 MB | 0 B/s, done.", false);
    CHECK(p.IsProgress && p.Phase == sgphLfsCheckout && p.Percent == 100 && p.Done == 3 && p.Total == 3 && p.Finished);
    CHECK(p.Name == "Checking out LFS objects" && p.Amount == "15 MB" && p.Rate == "0 B/s");
    p = SalGitProgressForStatusStream("Uploading LFS objects: 100% (3/3), 0 B | 0 B/s, done.", false);
    CHECK(p.IsProgress && p.Phase == sgphLfsUpload && p.Percent == 100 && p.Finished);
    // the new phase is known on stderr too
    CHECK(SalGitPhaseOf("Checking out LFS objects") == sgphLfsCheckout);
    CHECK(SalGitProgressForStatusStream("Checking out LFS objects:  50% (1/2)", true).Phase == sgphLfsCheckout);
    CHECK(SalGitPhaseIsLfs(sgphLfsDownload) && SalGitPhaseIsLfs(sgphLfsUpload) && SalGitPhaseIsLfs(sgphLfsCheckout));
    CHECK(!SalGitPhaseIsLfs(sgphReceiving) && !SalGitPhaseIsLfs(sgphUnknown) && !SalGitPhaseIsLfs(sgphNone));
    // not an ordered pack phase: the bar gives it the whole width
    CHECK(!SalGitPhaseOrdered(sgphLfsCheckout));
}

// FR-001 / edge cases: no other stdout line becomes the status (458 round 16's guarantee kept)
static void TestGitStdoutRefused510()
{
    const char* refused[] = {
        "Fix: 12",                                             // a commit subject in Git's exact form
        "Counting objects: 3",                                 // Git's own phase - never on stdout
        "Receiving objects:  45% (450/1000), 1.20 MiB | 2.00 MiB/s", // likewise
        "Rebasing (3/12)",                                     // likewise
        "remote: Downloading LFS objects:   1% (1/2)",         // a server's line belongs to stderr
        "Downloading LFS objects: 5% (1/2), see https://x",    // free text after the counter
        "Downloading LFS objects: 5% (1/2), token=abc",        // likewise
        "3 local objects, 3 retained, done.",                  // git lfs prune's counter
        "Downloading LFS objects",                             // no counter
        "",
    };
    for (const char* r : refused)
        CHECK(!SalGitProgressForStatusStream(r, false).IsProgress);
    std::string longLine = "Downloading LFS objects:  10% (1/10), 1 MB | 1 MB/s" + std::string(300, ' ') + "x";
    CHECK(!SalGitProgressForStatusStream(longLine, false).IsProgress);
    // stderr: exactly the 458 rule, whatever the phase
    const char* both[] = {"Counting objects: 3", "Receiving objects:  45% (450/1000), 1.20 MiB | 2.00 MiB/s",
                          "remote: Counting objects: 100% (12/12), done.", "Fix: 12", "Rebasing (3/12)",
                          "Downloading LFS objects: 5% (1/2), see https://x", "error: something: 5"};
    for (const char* b : both)
    {
        CSalGitProgressLine e = SalGitProgressForStatusStream(b, true);
        CSalGitProgressLine o = SalGitProgressForStatus(b);
        CHECK(e.IsProgress == o.IsProgress && e.Phase == o.Phase && e.Percent == o.Percent && e.Server == o.Server &&
              e.Name == o.Name && e.Amount == o.Amount && e.Rate == o.Rate);
    }
}

// FR-004: an LFS phase from stdout drives the step's bar like any other activity (503's bar pace)
static void TestGitLfsBar510()
{
    CSalGitBarPace b;
    CHECK(b.Feed(0, sgphNone, false, -1, false) == -1);         // contacting: the activity bar
    CHECK(b.Feed(0, sgphLfsDownload, false, 0, false) == 0);    // the first meter line: a value
    CHECK(b.Feed(0, sgphLfsDownload, false, 33, false) == 33);  // follows the percent over the whole bar
    CHECK(b.Feed(0, sgphLfsDownload, false, 67, false) == 67);
    CHECK(b.Feed(0, sgphLfsDownload, false, 50, false) == 67);  // never back within the activity
    CHECK(b.Feed(0, sgphLfsDownload, false, 100, false) == 100);
    CHECK(b.Feed(1, sgphNone, false, -1, false) == -1);         // the checkout step starts again
    CHECK(b.Feed(1, sgphLfsCheckout, false, 0, false) == 0);
    CHECK(b.Feed(1, sgphLfsCheckout, false, 100, false) == 100);
    // a push: the LFS upload of the pre-push hook, then Git's pack phases start again from 0 %
    CSalGitBarPace u;
    CHECK(u.Feed(0, sgphLfsUpload, false, 100, false) == 100);
    CHECK(u.Feed(0, sgphEnumerating, false, 100, false) == 2); // a new activity: from 0 %, Enumerating's band 0 - 2
}

// found on the way: `git lfs checkout` / `git lfs pull` without a path run without --literal-pathspecs
static void TestGitLiteralPathspecs510()
{
    CHECK(!SalGitLiteralPathspecsFor({"lfs", "checkout"}));
    CHECK(!SalGitLiteralPathspecsFor({"lfs", "pull"}));
    CHECK(SalGitLiteralPathspecsFor({"lfs", "checkout", "a*b.bin"})); // a path of the user's: literal
    CHECK(SalGitLiteralPathspecsFor({"lfs", "pull", "--include", "x"}));
    CHECK(SalGitLiteralPathspecsFor({"lfs", "fetch"}));
    CHECK(SalGitLiteralPathspecsFor({"lfs", "track", "--filename", "a*b.bin"}));
    CHECK(SalGitLiteralPathspecsFor({"checkout", "main"}));
    CHECK(SalGitLiteralPathspecsFor({"add", "--", "*.txt"}));
    CHECK(SalGitLiteralPathspecsFor({"lfs"}));
    CHECK(SalGitLiteralPathspecsFor({}));
    CHECK(SalGitLiteralPathspecsFor({"LFS", "checkout"})); // Git's commands are case-sensitive
}

static void TestGit510()
{
    TestGitLfsStdout510();
    TestGitStdoutRefused510();
    TestGitLfsBar510();
    TestGitLiteralPathspecs510();
}
