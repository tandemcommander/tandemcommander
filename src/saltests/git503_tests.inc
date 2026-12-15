// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// git503_tests.inc - feature 503 (the Git Client's feedback is calm: no flicker, no flash, a bar that
// never goes back, texts at a readable pace): saltests of the pure rules in src/common/salgitprogress.h.
// Included by saltests.cpp after git460_tests.inc.

#include "salgitprogress.h"

// FR-005: a text changes at most at its pace; the first value and an urgent one at once
static void TestGitPaced503()
{
    CSalGitPaced<std::wstring> p;
    CHECK(p.Feed(L"Counting", 1000, SALGIT_PHASE_DWELL_MS) && p.Shown == L"Counting"); // the first at once
    CHECK(!p.Feed(L"Counting", 1100, SALGIT_PHASE_DWELL_MS));                            // the same: no change
    CHECK(!p.Feed(L"Compressing", 1500, SALGIT_PHASE_DWELL_MS) && p.Shown == L"Counting"); // held 800 ms
    CHECK(!p.Feed(L"Compressing", 1799, SALGIT_PHASE_DWELL_MS) && p.Shown == L"Counting");
    CHECK(p.Feed(L"Compressing", 1800, SALGIT_PHASE_DWELL_MS) && p.Shown == L"Compressing" && p.Since == 1800);
    CHECK(p.Feed(L"Stopping", 1801, SALGIT_PHASE_DWELL_MS, true) && p.Shown == L"Stopping"); // urgent
    // a clock before the shown value's time (never "long ago"): the new value is taken, not stuck
    CHECK(p.Feed(L"x", 100, SALGIT_PHASE_DWELL_MS) && p.Shown == L"x");
    p.Reset();
    CHECK(!p.Has);
    // numbers: four a second at most
    CSalGitPaced<int> n;
    int changes = 0;
    for (unsigned long long t = 0; t < 1000; t += 10) // a new value every 10 ms for a second
        changes += n.Feed((int)t, 5000 + t, SALGIT_NUMBER_PACE_MS) ? 1 : 0;
    CHECK(changes == 4); // 5000, 5250, 5500, 5750
}

// FR-004: one bar across Git's phases; the bands never overlap backwards in the order Git runs them
static void TestGitBands503()
{
    CHECK(SalGitOverallPercent(sgphCounting, false, -1) == -1);
    CHECK(SalGitOverallPercent(sgphEnumerating, false, 100) == 2);
    CHECK(SalGitOverallPercent(sgphCounting, false, 0) == 2 && SalGitOverallPercent(sgphCounting, false, 100) == 5);
    CHECK(SalGitOverallPercent(sgphCompressing, true, 100) == 10);
    CHECK(SalGitOverallPercent(sgphWriting, false, 0) == 10 && SalGitOverallPercent(sgphWriting, false, 50) == 50);
    CHECK(SalGitOverallPercent(sgphWriting, false, 100) == 90);
    CHECK(SalGitOverallPercent(sgphResolving, true, 0) == 90 && SalGitOverallPercent(sgphResolving, true, 100) == 100);
    CHECK(SalGitOverallPercent(sgphReceiving, false, 100) == 80);
    CHECK(SalGitOverallPercent(sgphResolving, false, 0) == 80 && SalGitOverallPercent(sgphResolving, false, 100) == 90);
    CHECK(SalGitOverallPercent(sgphChecking, false, 100) == 92);
    CHECK(SalGitOverallPercent(sgphUpdating, false, 0) == 92 && SalGitOverallPercent(sgphUpdating, false, 100) == 100);
    CHECK(SalGitOverallPercent(sgphUnknown, false, 37) == 37);    // a phase the table does not order
    CHECK(SalGitOverallPercent(sgphLfsUpload, false, 250) == 100); // clamped
    // the order of a clone / fetch / pull: every phase's end is the next one's start or below
    const CSalGitPhase fetch[] = {sgphEnumerating, sgphCounting, sgphCompressing, sgphReceiving, sgphResolving, sgphChecking, sgphUpdating};
    for (size_t i = 0; i + 1 < sizeof(fetch) / sizeof(fetch[0]); i++)
        CHECK(SalGitOverallPercent(fetch[i], fetch[i] <= sgphCompressing, 100) <= SalGitOverallPercent(fetch[i + 1], false, 0));
    // a push: local counting / compressing / writing, then the server resolves
    const CSalGitPhase push[] = {sgphEnumerating, sgphCounting, sgphCompressing, sgphWriting};
    for (size_t i = 0; i + 1 < sizeof(push) / sizeof(push[0]); i++)
        CHECK(SalGitOverallPercent(push[i], false, 100) <= SalGitOverallPercent(push[i + 1], false, 0));
    CHECK(SalGitOverallPercent(sgphWriting, false, 100) <= SalGitOverallPercent(sgphResolving, true, 0));
}

// FR-004: the bar never goes back within a step and does not fall back to the activity bar
static void TestGitBarPace503()
{
    CSalGitBarPace b;
    CHECK(b.Feed(0, sgphNone, false, -1, false) == -1);         // no percent yet: the activity bar
    CHECK(b.Feed(0, sgphEnumerating, true, 100, false) == 2);   // a fetch: the server enumerates ...
    CHECK(b.Feed(0, sgphCounting, true, 100, false) == 5);      // ... and counts
    CHECK(b.Feed(0, sgphCompressing, true, 0, false) == 5);     // the next phase starts at 0 %: no jump back
    CHECK(b.Feed(0, sgphCompressing, true, 100, false) == 10);
    CHECK(b.Feed(0, sgphReceiving, false, 0, false) == 10);
    CHECK(b.Feed(0, sgphNone, false, -1, false) == 10);         // a line without a percent: kept, no mode switch
    CHECK(b.Feed(0, sgphReceiving, false, 50, false) == 45);
    CHECK(b.Feed(0, sgphReceiving, false, 40, false) == 45);    // Git's percent went back: kept
    CHECK(b.Feed(0, sgphUnknown, false, 1, false) == 45);       // an unordered phase's small percent: kept
    CHECK(b.Feed(0, sgphResolving, false, 100, true) == -1);    // stopping: the activity bar ...
    CHECK(b.Value == 90);                                       // ... the value kept
    CHECK(b.Feed(1, sgphNone, false, -1, false) == -1);         // a new step starts again
    // 503 review 2: the activity starts at its first phase - a branch switch prints only
    // "Updating files", which fills the whole bar (451's "Updating files: 45%" reads 45 %)
    CHECK(b.Feed(1, sgphUpdating, false, 0, false) == 0);
    CHECK(b.Feed(1, sgphUpdating, false, 45, false) == 45);
    CHECK(b.Feed(1, sgphUpdating, false, 100, false) == 100);
    // another activity in the step (LFS content filtered after the files): from 0 %, no activity bar
    CHECK(b.Feed(1, sgphFiltering, false, -1, false) == 0);
    CHECK(b.Feed(1, sgphFiltering, false, 30, false) == 30);
    CHECK(b.Feed(1, sgphFiltering, false, 20, false) == 30);
    // `fetch --all`: the next remote's pack sequence starts again
    CSalGitBarPace f;
    CHECK(f.Feed(0, sgphEnumerating, true, 100, false) == 2);
    CHECK(f.Feed(0, sgphReceiving, false, 100, false) == 80);
    CHECK(f.Feed(0, sgphResolving, false, 100, false) == 90);
    CHECK(f.Feed(0, sgphChecking, false, 100, false) == 92);   // still the same sequence
    CHECK(f.Feed(0, sgphEnumerating, true, 0, false) == 0);    // the next remote
    CHECK(f.Feed(0, sgphReceiving, false, 50, false) == 45);
    // a push with LFS: the LFS upload, then the pack - each fills the bar
    CSalGitBarPace p;
    CHECK(p.Feed(0, sgphLfsUpload, false, 100, false) == 100);
    CHECK(p.Feed(0, sgphEnumerating, false, 0, false) == 0);
    CHECK(p.Feed(0, sgphWriting, false, 50, false) == 50);
    CHECK(p.Feed(0, sgphResolving, true, 50, false) == 95);
    // a first phase found late (no enumerating seen): its band start is 0 %
    CSalGitBarPace r;
    CHECK(r.Feed(0, sgphReceiving, false, 0, false) == 0);
    CHECK(r.Feed(0, sgphReceiving, false, 50, false) == 38);   // 10..80 of 10..100
    CHECK(r.Feed(0, sgphResolving, false, 100, false) == 88);
    // an unknown phase: drives the bar only as the step's first
    CSalGitBarPace u;
    CHECK(u.Feed(0, sgphUnknown, false, 37, false) == 37);
    CHECK(u.Feed(0, sgphUnknown, false, 60, false) == 60);
    CHECK(u.Feed(0, sgphRebasing, false, 25, false) == 25);    // a known activity after it
    CHECK(u.Feed(0, sgphUnknown, false, 90, false) == 25);     // inside an activity: kept
    CHECK(u.Feed(0, sgphRebasing, false, 50, false) == 50);
}

// FR-001, FR-006: shown at least a second; the hold ends; a clock before the start never holds forever
static void TestGitShowHold503()
{
    CSalGitShowHold h;
    CHECK(!h.Step(false, 1000));
    CHECK(h.Step(true, 1300) && h.ShownAt == 1300);
    CHECK(h.Step(true, 1400) && h.ShownAt == 1300); // the first time stays
    CHECK(h.Step(false, 1500) && h.Holding(false, 1500));
    CHECK(h.Step(false, 2299) && !h.Holding(true, 2299));
    CHECK(!h.Step(false, 2300) && h.ShownAt == 0); // a second after it came: gone
    CHECK(!h.Step(false, 2301));
    CHECK(h.Step(true, 0) && h.ShownAt == 1); // a zero clock still counts as shown
    CHECK(!h.Step(false, 0)); // the clock went back: not held
    h.Reset();
    CHECK(h.Step(true, 5000) && !h.Step(false, 4000)); // a clock before the start: not held
    CHECK(SalGitLingerMs(0, 100) == 0);
    CHECK(SalGitLingerMs(1000, 1300) == 700);
    CHECK(SalGitLingerMs(1000, 2000) == 0 && SalGitLingerMs(1000, 900) == 0);
}

// FR-002: the veil's opacity comes in and goes out, ending exactly where it should
static void TestGitFade503()
{
    CHECK(SalGitFadeAlpha(0, 150, 0, SALGIT_VEIL_FADE_IN_MS) == 0);
    CHECK(SalGitFadeAlpha(0, 150, 75, SALGIT_VEIL_FADE_IN_MS) == 75);
    CHECK(SalGitFadeAlpha(0, 150, 150, SALGIT_VEIL_FADE_IN_MS) == 150);
    CHECK(SalGitFadeAlpha(0, 150, 9999, SALGIT_VEIL_FADE_IN_MS) == 150);
    CHECK(SalGitFadeAlpha(150, 0, 100, SALGIT_VEIL_FADE_OUT_MS) == 75);
    CHECK(SalGitFadeAlpha(150, 0, 200, SALGIT_VEIL_FADE_OUT_MS) == 0);
    CHECK(SalGitFadeAlpha(170, 0, 0, 0) == 0); // no animation: at once
    // the strip comes with the window now (503: 0.3 s, was 0.4 s)
    CHECK(SALGIT_STRIP_DELAY_MS == SALGIT_WINDOW_DELAY_MS);
}

static void TestGit503()
{
    TestGitPaced503();
    TestGitBands503();
    TestGitBarPace503();
    TestGitShowHold503();
    TestGitFade503();
}
