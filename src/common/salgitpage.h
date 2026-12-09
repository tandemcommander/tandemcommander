// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// salgitpage.h - feature 452: pure rules of the Git Client's "New Tab" page (header only,
// saltests in src/saltests/git452_tests.inc; contract specs/452-git-client-new-tab-panel/
// contracts/page-rules.md):
//   - the tab strip's items: the repository tabs with the page inserted before tab 'pagePos';
//     the mapping between strip indices and tab indices both ways;
//   - where a repository opened by a request goes (the page's place, its open tab, a new tab) -
//     a request carries the serial of the page it was made on (0 = another route), so a late
//     result never lands on a page opened after it;
//   - what a "not inside a Git repository" result does (silent for a restore, this page, or the
//     page shown for the folder);
//   - the tab shown after the page closes, Ctrl+Tab over the strip, the panel item focused after
//     a recent entry is removed.

#pragma once

// the strip's item count
inline int SalGitStripCount(int tabs, bool page)
{
    return (tabs < 0 ? 0 : tabs) + (page ? 1 : 0);
}

// the page's position kept inside 0..tabs
inline int SalGitClampPagePos(int pagePos, int tabs)
{
    if (tabs < 0)
        tabs = 0;
    return pagePos < 0 ? 0 : pagePos > tabs ? tabs
                                            : pagePos;
}

// the page's strip index, -1 when there is no page
inline int SalGitPageStrip(int tabs, bool page, int pagePos)
{
    return page ? SalGitClampPagePos(pagePos, tabs) : -1;
}

// strip index -> tab index; -1 = the page, -2 = out of range
inline int SalGitStripToTab(int strip, int tabs, bool page, int pagePos)
{
    if (strip < 0 || strip >= SalGitStripCount(tabs, page))
        return -2;
    if (!page)
        return strip;
    int p = SalGitClampPagePos(pagePos, tabs);
    if (strip == p)
        return -1;
    return strip < p ? strip : strip - 1;
}

// tab index -> strip index; -2 = out of range
inline int SalGitTabToStrip(int tab, int tabs, bool page, int pagePos)
{
    if (tab < 0 || tab >= tabs)
        return -2;
    if (!page)
        return tab;
    return tab < SalGitClampPagePos(pagePos, tabs) ? tab : tab + 1;
}

// the page's position after the repository tab 'closedTab' was removed
inline int SalGitPagePosAfterClose(int pagePos, int closedTab)
{
    return closedTab >= 0 && closedTab < pagePos ? pagePos - 1 : pagePos;
}

// where the repository of a request goes
enum CSalGitPlace
{
    sgplNone,                  // nothing changes (a restore of a repository already open)
    sgplActivateOpen,          // its open tab becomes active
    sgplActivateOpenClosePage, // its open tab becomes active and the page it was chosen on closes
    sgplReplacePage,           // it takes the page's place (position) and becomes active
    sgplAppendActivate,        // a new tab at the end, active
    sgplAppendQuiet,           // a new tab at the end, the active tab stays (a restore)
};

// openIndex: the tab that already holds the repository (-1 none); requestSerial: the serial of
// the page the request was made on (0 = another route); pageExists / pageSerial: the page now;
// interactive: the user asked for it (FALSE = a tab of the last session restored at the start);
// somethingActive: a repository tab or the page is active; tabs: the repository tabs now;
// pageHasFolder: the page shows the line of a folder that is not a repository
// 459: a page that is the window's only tab is its empty state (there is no window without a
// tab) - a repository of any route takes its place, a restore only when it has no folder line
// (the page shown for a folder stays active while the last session's tabs come behind it)
inline CSalGitPlace SalGitPagePlace(int openIndex, unsigned requestSerial, bool pageExists, unsigned pageSerial,
                                    bool interactive, bool somethingActive, int tabs, bool pageHasFolder)
{
    bool lonePage = pageExists && tabs <= 0;
    bool fromPage = (requestSerial != 0 && pageExists && requestSerial == pageSerial) ||
                    (lonePage && (interactive || !pageHasFolder));
    if (openIndex >= 0)
    {
        if (!interactive)
            return sgplNone; // a restore never takes the active tab's place
        return fromPage ? sgplActivateOpenClosePage : sgplActivateOpen;
    }
    if (fromPage)
        return sgplReplacePage;
    return interactive || !somethingActive ? sgplAppendActivate : sgplAppendQuiet;
}

// what a "not inside a Git repository" result does
enum CSalGitNotRepo
{
    sgnrSilent,   // a restore of the last session: skipped without a word
    sgnrThisPage, // the page the request was made on gets the folder (and becomes active)
    sgnrShowPage, // the page (the one that exists, else a new one) is shown for the folder
};

inline CSalGitNotRepo SalGitNotRepoAction(bool restore, unsigned requestSerial, bool pageExists, unsigned pageSerial)
{
    if (restore)
        return sgnrSilent;
    if (requestSerial != 0 && pageExists && requestSerial == pageSerial)
        return sgnrThisPage;
    return sgnrShowPage;
}

// 459: "+", File > New Tab and Ctrl+T are on unless the page is the active tab (at most one page:
// on the active page they could do nothing - they never do visibly nothing)
inline bool SalGitNewTabOn(bool pageActive)
{
    return !pageActive;
}

// the tab active after the page closes (the page is not counted in 'tabs'): the tab that was
// active before the page if it still exists, else the tab now at the page's position, else the
// last one; -1 = no tab remains: the window closes (459 - there is no window without a tab)
inline int SalGitPageCloseTarget(int prevTabIndex, int pagePos, int tabs)
{
    if (tabs <= 0)
        return -1;
    if (prevTabIndex >= 0 && prevTabIndex < tabs)
        return prevTabIndex;
    int p = SalGitClampPagePos(pagePos, tabs);
    return p < tabs ? p : tabs - 1;
}

// Ctrl+Tab (back = Ctrl+Shift+Tab) over the strip: the strip index to activate, -1 = nothing
inline int SalGitStripCycle(int activeStrip, int stripCount, bool back)
{
    if (stripCount <= 0)
        return -1;
    if (activeStrip < 0 || activeStrip >= stripCount)
        return back ? stripCount - 1 : 0;
    return (activeStrip + (back ? stripCount - 1 : 1)) % stripCount;
}

// the recent item focused after recent item 'index' of 'recentBefore' was removed: the next one
// (it moves into the same index), else the previous one; -1 = none left (focus the last action)
inline int SalGitFocusAfterRemove(int index, int recentBefore)
{
    int after = recentBefore - 1;
    if (after <= 0)
        return -1;
    if (index < 0)
        return 0;
    return index < after ? index : after - 1;
}
