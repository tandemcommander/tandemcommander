// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// git452_tests.inc - feature 452 (the Git Client's "New Tab" page): saltests of the pure rules
// in src/common/salgitpage.h (contract specs/452-git-client-new-tab-panel/contracts/page-rules.md).
// Included by saltests.cpp after git451_tests.inc.

#include "salgitpage.h"

static void TestGitPageMapping452()
{
    // no page: the identity
    CHECK(SalGitStripCount(3, false) == 3 && SalGitStripCount(0, false) == 0 && SalGitStripCount(-1, false) == 0);
    CHECK(SalGitStripToTab(0, 3, false, 0) == 0 && SalGitStripToTab(2, 3, false, 0) == 2 && SalGitStripToTab(3, 3, false, 0) == -2);
    CHECK(SalGitTabToStrip(1, 3, false, 0) == 1 && SalGitTabToStrip(3, 3, false, 0) == -2 && SalGitTabToStrip(-1, 3, false, 0) == -2);
    CHECK(SalGitPageStrip(3, false, 1) == -1);
    // the page alone
    CHECK(SalGitStripCount(0, true) == 1 && SalGitStripToTab(0, 0, true, 0) == -1 && SalGitStripToTab(1, 0, true, 0) == -2);
    CHECK(SalGitPageStrip(0, true, 5) == 0); // clamped
    // the page at the start, in the middle, at the end of three tabs
    CHECK(SalGitStripToTab(0, 3, true, 0) == -1 && SalGitStripToTab(1, 3, true, 0) == 0 && SalGitStripToTab(3, 3, true, 0) == 2);
    CHECK(SalGitStripToTab(1, 3, true, 1) == -1 && SalGitStripToTab(0, 3, true, 1) == 0 && SalGitStripToTab(2, 3, true, 1) == 1);
    CHECK(SalGitStripToTab(3, 3, true, 3) == -1 && SalGitStripToTab(2, 3, true, 3) == 2 && SalGitStripToTab(4, 3, true, 3) == -2);
    CHECK(SalGitStripToTab(-1, 3, true, 3) == -2);
    CHECK(SalGitTabToStrip(0, 3, true, 0) == 1 && SalGitTabToStrip(0, 3, true, 1) == 0 && SalGitTabToStrip(1, 3, true, 1) == 2);
    CHECK(SalGitTabToStrip(2, 3, true, 3) == 2 && SalGitTabToStrip(2, 3, true, 9) == 2); // a position past the end = the end
    CHECK(SalGitPageStrip(3, true, 1) == 1 && SalGitPageStrip(3, true, -4) == 0);
    // round trip for every tab count and page position
    bool ok = true;
    for (int tabs = 0; tabs <= 5; tabs++)
        for (int pos = 0; pos <= tabs; pos++)
        {
            int pageSeen = 0;
            for (int s = 0; s < SalGitStripCount(tabs, true); s++)
            {
                int t = SalGitStripToTab(s, tabs, true, pos);
                if (t == -1)
                    pageSeen++;
                else if (t < 0 || SalGitTabToStrip(t, tabs, true, pos) != s)
                    ok = false;
            }
            for (int t = 0; t < tabs; t++)
                if (SalGitStripToTab(SalGitTabToStrip(t, tabs, true, pos), tabs, true, pos) != t)
                    ok = false;
            if (pageSeen != 1 || SalGitPageStrip(tabs, true, pos) != pos)
                ok = false;
        }
    CHECK(ok);
    // a tab closed before / at / after the page
    CHECK(SalGitPagePosAfterClose(2, 0) == 1 && SalGitPagePosAfterClose(2, 1) == 1);
    CHECK(SalGitPagePosAfterClose(2, 2) == 2 && SalGitPagePosAfterClose(2, 5) == 2 && SalGitPagePosAfterClose(0, 0) == 0);
    CHECK(SalGitPagePosAfterClose(2, -1) == 2);
    CHECK(SalGitClampPagePos(-1, 3) == 0 && SalGitClampPagePos(7, 3) == 3 && SalGitClampPagePos(2, 3) == 2 && SalGitClampPagePos(2, -1) == 0);
}

static void TestGitPagePlace452()
{
    // already open: from the page that still exists -> its tab, and the page closes
    CHECK(SalGitPagePlace(1, 7, true, 7, true, true, 2, false) == sgplActivateOpenClosePage);
    // already open: another route, a stale serial (the page was replaced since), no page
    CHECK(SalGitPagePlace(1, 0, true, 7, true, true, 2, false) == sgplActivateOpen);
    CHECK(SalGitPagePlace(1, 6, true, 7, true, true, 2, false) == sgplActivateOpen);
    CHECK(SalGitPagePlace(1, 7, false, 7, true, true, 0, false) == sgplActivateOpen);
    // already open, a restore: never moves the active tab
    CHECK(SalGitPagePlace(0, 0, true, 7, false, true, 2, false) == sgplNone);
    CHECK(SalGitPagePlace(0, 0, false, 0, false, false, 0, false) == sgplNone);
    // a new repository from the page -> its place (also a late one: a clone, the trust question)
    CHECK(SalGitPagePlace(-1, 7, true, 7, true, true, 2, false) == sgplReplacePage);
    CHECK(SalGitPagePlace(-1, 7, true, 7, true, false, 2, false) == sgplReplacePage);
    // from a page that is gone or was replaced, or from another route -> a new tab, active
    CHECK(SalGitPagePlace(-1, 7, false, 0, true, true, 0, false) == sgplAppendActivate);
    CHECK(SalGitPagePlace(-1, 6, true, 7, true, true, 2, false) == sgplAppendActivate);
    CHECK(SalGitPagePlace(-1, 0, true, 7, true, true, 2, false) == sgplAppendActivate);
    // a restore: active only when nothing is - the page counts as active (it stays)
    CHECK(SalGitPagePlace(-1, 0, false, 0, false, false, 0, false) == sgplAppendActivate);
    CHECK(SalGitPagePlace(-1, 0, false, 0, false, true, 0, false) == sgplAppendQuiet);
    CHECK(SalGitPagePlace(-1, 0, true, 3, false, true, 2, false) == sgplAppendQuiet);
}

static void TestGitPageNotRepo452()
{
    CHECK(SalGitNotRepoAction(true, 0, false, 0) == sgnrSilent);
    CHECK(SalGitNotRepoAction(true, 4, true, 4) == sgnrSilent); // a restore is silent whatever the page
    CHECK(SalGitNotRepoAction(false, 4, true, 4) == sgnrThisPage);
    CHECK(SalGitNotRepoAction(false, 0, true, 4) == sgnrShowPage);
    CHECK(SalGitNotRepoAction(false, 3, true, 4) == sgnrShowPage);  // a stale page serial
    CHECK(SalGitNotRepoAction(false, 4, false, 4) == sgnrShowPage); // the page closed meanwhile
    CHECK(SalGitNotRepoAction(false, 0, false, 0) == sgnrShowPage);
}

static void TestGitPageCloseCycle452()
{
    // the tab that was active before the page
    CHECK(SalGitPageCloseTarget(1, 3, 3) == 1 && SalGitPageCloseTarget(0, 0, 1) == 0);
    // it was closed meanwhile: the tab at the page's position, else the last
    CHECK(SalGitPageCloseTarget(-1, 1, 3) == 1 && SalGitPageCloseTarget(-1, 3, 3) == 2 && SalGitPageCloseTarget(5, 9, 3) == 2);
    CHECK(SalGitPageCloseTarget(-1, 0, 2) == 0);
    // no tab remains: the window closes (459 - no window without a tab)
    CHECK(SalGitPageCloseTarget(-1, 0, 0) == -1 && SalGitPageCloseTarget(0, 0, 0) == -1);
    // Ctrl+Tab / Ctrl+Shift+Tab
    CHECK(SalGitStripCycle(0, 3, false) == 1 && SalGitStripCycle(2, 3, false) == 0);
    CHECK(SalGitStripCycle(0, 3, true) == 2 && SalGitStripCycle(1, 3, true) == 0);
    CHECK(SalGitStripCycle(0, 1, false) == 0 && SalGitStripCycle(0, 1, true) == 0);
    CHECK(SalGitStripCycle(0, 0, false) == -1);
    CHECK(SalGitStripCycle(-1, 3, false) == 0 && SalGitStripCycle(-1, 3, true) == 2 && SalGitStripCycle(7, 3, false) == 0);
}

static void TestGitFocusAfterRemove452()
{
    CHECK(SalGitFocusAfterRemove(1, 4) == 1); // the next one moves into its index
    CHECK(SalGitFocusAfterRemove(0, 4) == 0);
    CHECK(SalGitFocusAfterRemove(3, 4) == 2); // the last one: the previous
    CHECK(SalGitFocusAfterRemove(1, 2) == 0 && SalGitFocusAfterRemove(0, 2) == 0);
    CHECK(SalGitFocusAfterRemove(0, 1) == -1); // none left: the last action
    CHECK(SalGitFocusAfterRemove(0, 0) == -1 && SalGitFocusAfterRemove(-1, 3) == 0);
}

// 459: the page that is the window's only tab is its empty state; "+" off on the active page
static void TestGitLonePage459()
{
    // an interactive request of another route (the menu, a key, the main window): the lone page's place
    CHECK(SalGitPagePlace(-1, 0, true, 7, true, true, 0, false) == sgplReplacePage);
    CHECK(SalGitPagePlace(-1, 0, true, 7, true, true, 0, true) == sgplReplacePage);  // also a page shown for a folder
    CHECK(SalGitPagePlace(-1, 6, true, 7, true, true, 0, false) == sgplReplacePage); // a stale serial too
    // a restore of the last session: the place of a page without a folder line, else behind it
    CHECK(SalGitPagePlace(-1, 0, true, 7, false, true, 0, false) == sgplReplacePage);
    CHECK(SalGitPagePlace(-1, 0, true, 7, false, true, 0, true) == sgplAppendQuiet);
    // negative controls: the page beside repository tabs keeps 452's rules (FR-008), no page = 452
    CHECK(SalGitPagePlace(-1, 0, true, 7, true, true, 1, false) == sgplAppendActivate);
    CHECK(SalGitPagePlace(-1, 0, true, 7, false, true, 1, false) == sgplAppendQuiet);
    CHECK(SalGitPagePlace(-1, 0, false, 0, true, false, 0, false) == sgplAppendActivate);
    CHECK(SalGitPagePlace(-1, 0, false, 0, false, false, 0, true) == sgplAppendActivate);
    // "+" / File > New Tab / Ctrl+T
    CHECK(!SalGitNewTabOn(true) && SalGitNewTabOn(false));
}

// 462: the page is always the strip's last item (the frame passes pagePos = tabs), the restored
// tabs come back in the saved order, the saved active tab, moving a tab by drag and by keys
static void TestGitPageLast462()
{
    // pagePos = tabs: the page is the last strip item and every tab keeps its index
    for (int tabs = 0; tabs <= 6; tabs++)
    {
        CHECK(SalGitPageStrip(tabs, true, tabs) == tabs);
        for (int t = 0; t < tabs; t++)
            CHECK(SalGitTabToStrip(t, tabs, true, tabs) == t && SalGitStripToTab(t, tabs, true, tabs) == t);
        CHECK(SalGitStripToTab(tabs, tabs, true, tabs) == -1);
    }
    // negative control: the defect - the page created at position 0 before three restored tabs
    // were appended stays first (452's stored position); the frame no longer stores it
    CHECK(SalGitPageStrip(3, true, 0) == 0);
}

static void TestGitRestoreOrder462()
{
    // the ranks of the tabs open so far; a tab without a rank (-1) goes to the end
    int none[1] = {0};
    CHECK(SalGitRestoreInsertAt(none, 0, 2) == 0 && SalGitRestoreInsertAt(nullptr, 0, -1) == 0);
    int a[3] = {0, 2, 4};
    CHECK(SalGitRestoreInsertAt(a, 3, 1) == 1 && SalGitRestoreInsertAt(a, 3, 3) == 2 && SalGitRestoreInsertAt(a, 3, 5) == 3);
    CHECK(SalGitRestoreInsertAt(a, 3, -1) == 3);
    // a tab of this session (no rank) stays after the restored ones
    int b[2] = {1, -1};
    CHECK(SalGitRestoreInsertAt(b, 2, 0) == 0 && SalGitRestoreInsertAt(b, 2, 2) == 1 && SalGitRestoreInsertAt(b, 2, -1) == 2);
    // review 462 #7: a tab of this session the user dragged in front of the restored ones stays
    // there - a later restore goes after the last restored tab, not before the first unranked one
    int c[3] = {-1, 0, 1};
    CHECK(SalGitRestoreInsertAt(c, 3, 2) == 3 && SalGitRestoreInsertAt(c, 3, -1) == 3);
    int d[1] = {-1};
    CHECK(SalGitRestoreInsertAt(d, 1, 0) == 0); // (only tabs of this session: the restore goes first)
    int e[4] = {0, -1, 2, -1};                  // (an unranked tab dragged between restored ones)
    CHECK(SalGitRestoreInsertAt(e, 4, 1) == 2 && SalGitRestoreInsertAt(e, 4, 3) == 3);
    // property: every order in which the lookups of 5 saved tabs end gives the saved order
    int perm[5] = {0, 1, 2, 3, 4};
    bool allOk = true;
    int perms = 0;
    do
    {
        int ranks[5];
        int n = 0;
        for (int k = 0; k < 5; k++)
        {
            int at = SalGitRestoreInsertAt(ranks, n, perm[k]);
            for (int j = n; j > at; j--)
                ranks[j] = ranks[j - 1];
            ranks[at] = perm[k];
            n++;
        }
        for (int k = 0; k < 5; k++)
            if (ranks[k] != k)
                allOk = false;
        perms++;
    } while (std::next_permutation(perm, perm + 5));
    CHECK(allOk && perms == 120);
    // negative control: appending in the order of arrival (before 462: rank -1 for every tab)
    // keeps the arrival order 2, 0, 1 - not the saved one
    {
        int arrival[3] = {2, 0, 1}, got[3], n = 0;
        for (int k = 0; k < 3; k++)
        {
            int at = SalGitRestoreInsertAt(got, n, -1);
            got[at] = arrival[k];
            n++;
        }
        CHECK(got[0] == 2 && got[1] == 0 && got[2] == 1);
    }
}

static void TestGitRestorePlace462()
{
    // not a restore, or not waiting for the saved active tab: unchanged
    CHECK(SalGitRestorePlace(sgplReplacePage, false, true, false, true) == sgplReplacePage);
    CHECK(SalGitRestorePlace(sgplReplacePage, true, false, false, true) == sgplReplacePage);
    CHECK(SalGitRestorePlace(sgplNone, true, true, true, true) == sgplNone);
    // the saved active tab takes the start page's place while that page is still active
    CHECK(SalGitRestorePlace(sgplAppendQuiet, true, true, true, true) == sgplReplacePage);
    CHECK(SalGitRestorePlace(sgplReplacePage, true, true, true, false) == sgplAppendQuiet);
    // the other restored tabs come quietly: the lone page is not replaced, nothing is activated
    CHECK(SalGitRestorePlace(sgplReplacePage, true, true, false, true) == sgplAppendQuiet);
    CHECK(SalGitRestorePlace(sgplAppendActivate, true, true, false, true) == sgplAppendQuiet);
    CHECK(SalGitRestorePlace(sgplAppendQuiet, true, true, false, true) == sgplAppendQuiet);
}

static void TestGitDragSlot462()
{
    // four tabs of width 100 (x 0..400), the dragged one at slot 0
    int w[4] = {100, 100, 100, 100};
    CHECK(SalGitDragSlot(w, 4, 0, 3, 50) == 0);
    CHECK(SalGitDragSlot(w, 4, 0, 3, 149) == 0 && SalGitDragSlot(w, 4, 0, 3, 151) == 1);
    CHECK(SalGitDragSlot(w, 4, 0, 3, 260) == 2 && SalGitDragSlot(w, 4, 0, 3, 399) == 3);
    CHECK(SalGitDragSlot(w, 4, 0, 3, 5000) == 3 && SalGitDragSlot(w, 4, 0, 2, 5000) == 2); // maxSlot: the page excluded
    CHECK(SalGitDragSlot(w, 4, 3, 3, -50) == 0 && SalGitDragSlot(w, 4, 3, 3, 251) == 3 && SalGitDragSlot(w, 4, 3, 3, 249) == 2);
    CHECK(SalGitDragSlot(nullptr, 0, 0, 0, 10) == 0 && SalGitDragSlot(w, 1, 0, 0, 999) == 0);
    // unequal widths: a narrow tab dragged over a wide one does not flip back at a fixed pointer
    int u[2] = {200, 90}; // shown: wide, narrow(dragged at slot 1)
    int s = SalGitDragSlot(u, 2, 1, 1, 99);
    CHECK(s == 0);
    int u2[2] = {90, 200}; // after the move: narrow(dragged at 0), wide
    CHECK(SalGitDragSlot(u2, 2, 0, 1, 99) == 0);
    // property: random widths, the pointer swept right then left over the strip - at every
    // pointer position the slot reached is a fixed point (asking again changes nothing)
    unsigned seed = 462;
    bool stable = true;
    for (int round = 0; round < 300 && stable; round++)
    {
        int n = 2 + (int)((seed = seed * 1103515245u + 12345u) >> 16) % 7;
        int ws[9];
        int total = 0;
        for (int i = 0; i < n; i++)
        {
            ws[i] = 60 + (int)((seed = seed * 1103515245u + 12345u) >> 16) % 200;
            total += ws[i];
        }
        int maxSlot = n - 1 - (int)(((seed = seed * 1103515245u + 12345u) >> 16) % 2);
        if (maxSlot < 0)
            maxSlot = 0;
        int slot = 0;
        for (int pass = 0; pass < 2 && stable; pass++)
            for (int k = 0; k <= total + 40 && stable; k += 3)
            {
                int x = pass == 0 ? k - 20 : total + 20 - k;
                int ns = SalGitDragSlot(ws, n, slot, maxSlot, x);
                if (ns < 0 || ns > maxSlot)
                    stable = false;
                // move the dragged width to its new slot in the shown order
                int dw = ws[slot];
                if (ns < slot)
                    for (int j = slot; j > ns; j--)
                        ws[j] = ws[j - 1];
                else
                    for (int j = slot; j < ns; j++)
                        ws[j] = ws[j + 1];
                ws[ns] = dw;
                slot = ns;
                if (SalGitDragSlot(ws, n, slot, maxSlot, x) != slot)
                    stable = false;
            }
    }
    CHECK(stable);
}

static void TestGitTabMove462()
{
    CHECK(SalGitTabMoveTarget(1, 1, 3) == 2 && SalGitTabMoveTarget(1, -1, 3) == 0);
    CHECK(SalGitTabMoveTarget(2, 1, 3) == -1 && SalGitTabMoveTarget(0, -1, 3) == -1); // no wrap-around
    CHECK(SalGitTabMoveTarget(0, 1, 1) == -1 && SalGitTabMoveTarget(-1, 1, 3) == -1 && SalGitTabMoveTarget(1, 0, 3) == -1);
}

static void TestGitPage452()
{
    TestGitPageMapping452();
    TestGitPagePlace452();
    TestGitLonePage459();
    TestGitPageNotRepo452();
    TestGitPageCloseCycle452();
    TestGitFocusAfterRemove452();
    TestGitPageLast462();
    TestGitRestoreOrder462();
    TestGitRestorePlace462();
    TestGitDragSlot462();
    TestGitTabMove462();
}
