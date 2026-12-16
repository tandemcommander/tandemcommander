// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// git508_tests.inc - feature 508 (a Git Client tab read in the background shows its History when the
// user returns to it): saltests of SalGitHistoryOnRead and SalGitActivateHistory in
// src/common/salgitpage.h (contract specs/508-git-history-background-tab/contracts/history-rules.md).
// Included by saltests.cpp after git507_tests.inc (salgitpage.h comes with git452_tests.inc).

// the rules before 508 - the negative control: a read that ended for a hidden tab dropped its load,
// and the activation read only a tab never read or stale (with its history only when never read)
static CSalGitHistoryOnRead OldHistoryOnRead508(bool asked, bool refsChanged, bool, bool shown)
{
    return shown && (asked || refsChanged) ? sghrLoad : sghrNone;
}

static CSalGitActivateHistory OldActivateHistory508(bool loaded, bool stale, bool, bool)
{
    if (!loaded)
        return sgahReadWithHistory;
    return stale ? sgahRead : sgahNone;
}

// a tab's life in the window, driven by the rules: does the user see its history when it is shown?
struct CGitTab508
{
    bool Loaded = false, Stale = false, Wanted = false, Filtered = false, HistoryLoaded = false;
};

template <class OnRead>
static void ReadEnds508(CGitTab508& t, bool asked, bool refsChanged, bool shown, OnRead onRead)
{
    t.Loaded = true;
    t.Stale = false;
    CSalGitHistoryOnRead r = onRead(asked, refsChanged, t.Wanted, shown);
    if (r == sghrLoad)
    {
        t.HistoryLoaded = true;
        t.Wanted = false;
        t.Filtered = false;
    }
    else if (r == sghrKeep)
        t.Wanted = true;
}

// the activation; a read it starts ends while the tab is still shown
template <class OnRead, class OnActivate>
static void Activate508(CGitTab508& t, OnRead onRead, OnActivate onActivate)
{
    CSalGitActivateHistory a = onActivate(t.Loaded, t.Stale, t.Wanted, t.Filtered);
    if (a == sgahLoad)
    {
        t.HistoryLoaded = true;
        t.Wanted = false;
        t.Filtered = false;
    }
    else if (a == sgahRead || a == sgahReadWithHistory)
        ReadEnds508(t, a == sgahReadWithHistory, !t.Loaded, true, onRead);
}

// the item's scenario: a tab activated (its first read starts), the user switches away before the
// read ends, the read ends in the background, the user comes back
template <class OnRead, class OnActivate>
static bool SwitchDuringFirstRead508(OnRead onRead, OnActivate onActivate)
{
    CGitTab508 t;
    // the activation starts the first read (never read: with its history); it ends hidden
    CSalGitActivateHistory a = onActivate(t.Loaded, t.Stale, t.Wanted, t.Filtered);
    if (a != sgahReadWithHistory)
        return false;
    bool refsChanged = !t.Loaded; // (a first read always sees the references change)
    ReadEnds508(t, true, refsChanged, false, onRead);
    Activate508(t, onRead, onActivate);
    return t.HistoryLoaded;
}

static void TestGit508()
{
    // --- SalGitHistoryOnRead: every row ---
    for (int m = 0; m < 16; m++)
    {
        bool asked = (m & 1) != 0, refs = (m & 2) != 0, wanted = (m & 4) != 0, shown = (m & 8) != 0;
        CSalGitHistoryOnRead want = !(asked || refs || wanted) ? sghrNone : shown ? sghrLoad
                                                                                   : sghrKeep;
        CHECK(SalGitHistoryOnRead(asked, refs, wanted, shown) == want);
    }
    CHECK(SalGitHistoryOnRead(false, false, false, true) == sghrNone);  // an automatic read, nothing new
    CHECK(SalGitHistoryOnRead(true, false, false, false) == sghrKeep);  // F5 / an operation's end, hidden
    CHECK(SalGitHistoryOnRead(false, true, false, false) == sghrKeep);  // a first read, hidden
    CHECK(SalGitHistoryOnRead(false, false, true, true) == sghrLoad);   // a kept load, the tab shown now
    CHECK(SalGitHistoryOnRead(false, false, true, false) == sghrKeep);  // still hidden: still kept

    // --- SalGitActivateHistory: every row ---
    for (int m = 0; m < 16; m++)
    {
        bool loaded = (m & 1) != 0, stale = (m & 2) != 0, wanted = (m & 4) != 0, filtered = (m & 8) != 0;
        bool w = wanted || filtered;
        CSalGitActivateHistory want = !loaded ? sgahReadWithHistory : stale ? (w ? sgahReadWithHistory : sgahRead)
                                                                    : (w ? sgahLoad : sgahNone);
        CHECK(SalGitActivateHistory(loaded, stale, wanted, filtered) == want);
    }
    // the rows that were already right before 508 stay as they were (a loaded tab that wants nothing
    // is not read again: its selection and focus stay)
    for (int m = 0; m < 4; m++)
    {
        bool loaded = (m & 1) != 0, stale = (m & 2) != 0;
        CHECK(SalGitActivateHistory(loaded, stale, false, false) == OldActivateHistory508(loaded, stale, false, false));
    }
    CHECK(SalGitActivateHistory(true, false, false, false) == sgahNone);
    CHECK(SalGitActivateHistory(true, true, false, false) == sgahRead);
    CHECK(SalGitActivateHistory(true, false, true, false) == sgahLoad);            // the item's tab
    CHECK(SalGitActivateHistory(true, false, false, true) == sgahLoad);            // a filtered list
    CHECK(SalGitActivateHistory(true, true, true, false) == sgahReadWithHistory);  // stale and wanted: one read

    // --- the item's scenario, new rules and (negative control) the rules before 508 ---
    CHECK(SwitchDuringFirstRead508(SalGitHistoryOnRead, SalGitActivateHistory));
    CHECK(!SwitchDuringFirstRead508(OldHistoryOnRead508, OldActivateHistory508));
    // the old activation alone does not repair it (the kept wish is needed), nor the kept wish alone
    CHECK(!SwitchDuringFirstRead508(SalGitHistoryOnRead, OldActivateHistory508));
    CHECK(!SwitchDuringFirstRead508(OldHistoryOnRead508, SalGitActivateHistory));

    // a background read that finds the references changed (another program committed): kept, and
    // loaded on the return - one load, not two
    {
        CGitTab508 t;
        t.Loaded = true; // (HistoryLoaded false: the list shown is the one before the change)
        ReadEnds508(t, false, true, false, SalGitHistoryOnRead);
        CHECK(t.Wanted && !t.HistoryLoaded);
        Activate508(t, SalGitHistoryOnRead, SalGitActivateHistory);
        CHECK(t.HistoryLoaded && !t.Wanted);
        CSalGitActivateHistory again = SalGitActivateHistory(t.Loaded, t.Stale, t.Wanted, t.Filtered);
        CHECK(again == sgahNone); // the next return reads nothing
    }
    // a filtered list: the return loads it again without the filter, then nothing more
    {
        CGitTab508 t;
        t.Loaded = t.HistoryLoaded = t.Filtered = true;
        CHECK(OldActivateHistory508(t.Loaded, t.Stale, t.Wanted, t.Filtered) == sgahNone); // before: kept
        Activate508(t, SalGitHistoryOnRead, SalGitActivateHistory);
        CHECK(!t.Filtered && SalGitActivateHistory(t.Loaded, t.Stale, t.Wanted, t.Filtered) == sgahNone);
    }
}
